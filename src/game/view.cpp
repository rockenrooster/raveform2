#include "game/view.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace rv {

using sim::Ev;
using sim::Foe;

namespace {

V3 rgb(V4 v) { return {v.x, v.y, v.z}; }

struct FoeLook {
    Mdl m;
    float scale, y;
    u8 heart;    // 0 the palette's heart, 1..3 an accent
    float pale;  // how light its shell is
};
const FoeLook kLook[sim::kFoes] = {
    {Mdl::Tick, 1.15f, 0.18f, 0, 0.9f},   {Mdl::Note, 1.05f, 0.10f, 2, 1.1f},    {Mdl::Kick, 1.25f, 0.0f, 1, 0.8f},    {Mdl::Hat, 1.15f, 1.0f, 3, 1.2f},
    {Mdl::Snare, 1.15f, 0.0f, 2, 1.0f},   {Mdl::Wobble, 1.10f, 0.0f, 0, 1.0f},   {Mdl::Wobble, 0.60f, 0.0f, 0, 1.0f},  {Mdl::Echo, 1.15f, 0.35f, 1, 1.0f},
    {Mdl::Chord, 1.10f, 0.15f, 3, 1.0f},  {Mdl::Loop, 1.25f, 0.1f, 1, 0.9f},     {Mdl::Siren, 1.30f, 0.0f, 0, 0.8f},   {Mdl::Clap, 1.35f, 0.0f, 2, 0.9f},
    {Mdl::Sub, 1.25f, 0.0f, 0, 0.6f},     {Mdl::Glitch, 1.15f, 0.2f, 3, 1.0f},   {Mdl::ArpHead, 1.20f, 0.1f, 1, 1.1f}, {Mdl::ArpBody, 1.20f, 0.1f, 1, 1.0f},
    {Mdl::Peak, 1.05f, 0.1f, 0, 0.9f},    {Mdl::Drone, 1.15f, 4.4f, 0, 0.9f},    {Mdl::Phaser, 1.20f, 0.3f, 3, 1.0f},  {Mdl::Stereo, 1.20f, 0.2f, 2, 1.0f},
    {Mdl::Mute, 1.25f, 0.2f, 0, 0.35f},   {Mdl::Crackle, 1.0f, 0.45f, 1, 1.1f},
};

// Who is who (docs/DESIGN.md 10). The enemies of a side wear the one colour that nothing else has; the kinds lean a little toward its partner. What is
// ours is light in the dark and ink on the bright side. What the game gives is gold. What hurts is danger's.
V3 foeBody(const SidePal& p, int kind) {
    static constexpr float kLean[4] = {0.0f, 0.40f, 0.15f, 0.60f};
    return lerp(rgb(p.foe[0]), rgb(p.foe[1]), kLean[kLook[kind].heart & 3]);
}
V3 foeHeart(const SidePal& p, int sd) { return sd ? rgb(p.foe[1]) : lerp(rgb(p.foe[1]), V3{1, 1, 1}, 0.15f); }
V3 ours(const SidePal& p, int sd) { return sd ? rgb(p.acc[3]) : lerp(rgb(p.acc[3]), V3{1, 1, 1}, 0.40f); }
V3 gift(int sd) { return sd ? V3{0.53f, 0.20f, 0.0f} : V3{1.0f, 0.65f, 0.15f}; }

}  // namespace

const char* foeName(Foe f) { return sim::kFoe[int(f)].name; }

V3 cutColour(int cut) {
    if (cut >= sim::kMashAt) return {1.0f, 0.62f, 0.10f};  // gold
    auto light = [](u32 h) {
        const V3 v{float((h >> 16) & 255) / 255, float((h >> 8) & 255) / 255, float(h & 255) / 255};
        return V3{v.x * v.x, v.y * v.y, v.z * v.z};
    };
    auto strong = [](V3 c) { return maxv(c.x, maxv(c.y, c.z)) - minv(c.x, minv(c.y, c.z)); };
    const V3 a = light(sim::kCut[cut].colA), b = light(sim::kCut[cut].colB);
    return strong(a) > strong(b) ? a : b;
}

V3 singleColour(int k, int side) {
    const u32 h = sim::kSingle[k].col;
    const V3 v{float((h >> 16) & 255) / 255, float((h >> 8) & 255) / 255, float(h & 255) / 255};
    return V3{v.x * v.x, v.y * v.y, v.z * v.z} * (side ? 0.72f : 1.25f);
}

namespace {
// The colours round the wheel, for RAINBOW's fans and CONFETTI's sparks (none is danger's).
const V3 kWheel[7] = {{1, 1, 1}, {1.0f, 0.42f, 0.05f}, {1.0f, 0.85f, 0.08f}, {0.12f, 1.0f, 0.35f}, {0.08f, 0.70f, 1.0f}, {0.62f, 0.25f, 1.0f}, {1.0f, 0.22f, 0.85f}};
}

void Eye::reset() {
    for (Fx& f : fx_) f = Fx{};
    side = SideState{};
    shake = punch = split = flash = hurt = splitIn = splitOut = cheer = 0;
    finale_ = false;
    for (V4& s : shock) s = V4{};
    for (Pluck& p : pluck_) p = Pluck{};
}

// ---- Little helpers --------------------------------------------------------------------------------------------------------------

void Eye::ring(V2 at, float size, float dur, V3 col, int sd, float thick) {
    Fx& f = fx_[fxAt_ = (fxAt_ + 1) % countOf(fx_)];
    f = Fx{};
    f.kind = 0, f.side = u8(sd), f.pos = ground(at, 0.06f), f.col = col, f.dur = dur, f.size = size, f.k = thick;
}
void Eye::glow(V3 at, float size, float dur, V3 col, int sd) {
    Fx& f = fx_[fxAt_ = (fxAt_ + 1) % countOf(fx_)];
    f = Fx{};
    f.kind = 1, f.side = u8(sd), f.pos = at, f.col = col, f.dur = dur, f.size = size;
}
void Eye::sparks(DrawList& d, V3 at, int n, float speed, V3 a, V3 b, int sd, int kind, float size, float life, float spread, V3 dir) {
    n = int(float(n) * quality);
    if (n < 1) return;
    Burst u{};
    u.pos = v4(at, 0.25f);
    u.vel = {dir.x, dir.y, dir.z, spread};
    u.speed = {speed * 0.25f, speed, life * 0.5f, life * 1.5f};
    u.look = {size, float(kind), speed * 0.22f, float(sd)};
    u.n[1] = u32(n), u.n[3] = rng_.next();
    u.col[0] = packRgba8(a, 0.5f), u.col[1] = packRgba8(b, 0.42f);
    d.bursts.add(u);
}
void Eye::ink(DrawList& d, V2 at, float r, V3 c, float amount) { d.dye.add({{at.x, at.y, r, r}, {1, 0, kBlob, 0}, v4(c * (0.5f * minv(amount, 1.2f)), 0)}); }  // (never much: enemies have to stand out from it)
void Eye::push(DrawList& d, V2 at, float r, float k) { d.push.add({{at.x, at.y, r, r}, {1, 0, kPush, 0}, {k, 0, 0, 0}}); }
void Eye::thump(DrawList& d, V2 at, float r, float v) { d.ripple.add({{at.x, at.y, r, r}, {1, 0, kBlob, 0}, {0, v, 0, 0}}); }

// ---- What happened -------------------------------------------------------------------------------------------------------------------

void Eye::cannons(DrawList& d, const SidePal* pal, int each) {
    for (int i = 0; i < 12; ++i) {
        const V2 r = ddir(kTau * float(i) / 12) * 26.0f;
        Burst u{};
        u.pos = {r.x, 0.5f, r.y, 0.4f}, u.vel = {-r.x * 0.03f, 1, -r.y * 0.03f, 0.35f}, u.speed = {13, 24, 2.5f, 6}, u.look = {0.13f, kConfetti, 6, 2};
        u.n[1] = u32(float(each) * quality), u.n[3] = rng_.next();
        u.col[0] = packRgba8(rgb(pal[0].acc[i % 3]), 0.16f), u.col[1] = packRgba8(rgb(pal[1].acc[(i + 1) % 3]), 0.16f);
        d.bursts.add(u);
    }
}

// Over the heads of the crowd: a ball of light on side A, a cloud of coloured powder on side B.
void Eye::firework(DrawList& d, const SidePal* pal) {
    const int sd = side.side, i = rng_.i(3);
    const float a = -kPi / 2 + rng_.f(-1.25f, 1.25f);
    const V2 at = ddir(a) * rng_.f(29, 39);
    const V3 up{at.x, rng_.f(9, 17), at.y}, c = rgb(pal[sd].acc[i]), c2 = rgb(pal[sd].acc[(i + 1) % 3]);
    if (sd) {  // powder: three clouds that swell and drift, and what falls out of them
        for (int k = 0; k < 3; ++k) {
            const V3 o{rng_.f(-3.5f, 3.5f), rng_.f(-2, 2.5f), rng_.f(-2, 2)};
            glow(up + o, rng_.f(5.5f, 8.0f), rng_.f(1.0f, 1.6f), k == 1 ? c2 : c, 3);
        }
        sparks(d, up, 700, 13, c, c2, 2, kConfetti, 0.34f, 2.6f, 3);
        sparks(d, up, 260, 8, c2, c, 2, kDrop, 0.22f, 1.6f, 3);
    } else {
        sparks(d, up, 900, 17, c, {1, 1, 1}, 2, kSpark, 0.15f, 1.7f, 3);
        sparks(d, up, 260, 8, c2, c, 2, kEmber, 0.24f, 2.4f, 3);
        glow(up, 9.0f, 0.45f, lerp(c, {1, 1, 1}, 0.35f) * 2.2f, 2);
        d.light.add({{at.x * 0.72f, at.y * 0.72f, 12, 12}, {1, 0, kLight, 0}, v4(c * 1.6f, 0)});
    }
}

void Eye::turn(V2 centre, int to) {
    side.wave = true, side.centre = centre, side.radius = 0.2f, side.side = to, side.glow = 1;
    if (closing()) side.split = false, splitOut = 0;
    told = true;
}

void Eye::close() { splitOut = maxv(splitOut, 0.001f); }

void Eye::settle(int to, bool dropping) {
    side.side = to, side.wave = false, splitOut = 0;
    if (dropping && !side.split) side.normal = norm(V2{0.94f, 0.3f}), splitIn = 1;
    side.split = dropping;
}

void Eye::event(const sim::Event& e, const sim::World& w, DrawList& d, const SidePal* pal) {
    const int sd = e.side < 2 ? e.side : side.side;
    const SidePal& P = pal[sd];
    const V3 own = rgb(P.acc[3]), danger = rgb(P.danger), white{1, 1, 1};
    const bool mine = e.side >= 2 || e.side == side.side || side.split;
    switch (e.type) {
        case Ev::Shoot: {  // a note: the nose flashes, a strong one leaves a ring, a string is plucked
            const V3 c = ours(pal[0], 0);
            const bool strong = e.w > 0.5f, fast = w.p[e.a & 1].steps > 4;  // (in the fast gears only the strong ones ring: too many would drown the ship in light)
            d.push.add({{e.pos.x, e.pos.y, 1.5f, 0.8f}, {e.dir.x, e.dir.y, kBlob, 0}, {e.dir.x * 1.6f, e.dir.y * 1.6f, 0, 0}});
            glow(ground(e.pos, 0.6f), strong ? 1.1f : (fast ? 0.5f : 0.8f), 0.09f, c * (strong ? 1.6f : (fast ? 0.6f : 1.1f)), 0);
            if (fast && !strong) break;
            if (strong) ring(w.p[e.a & 1].pos, 2.4f, 0.22f, c * 0.9f, 0, 0.07f);
            strike_[e.a & 1] = strong ? 1.0f : 0.7f;
            Pluck& k = pluck_[pluckAt_ = (pluckAt_ + 1) % countOf(pluck_)];
            k = Pluck{};
            k.from = e.pos, k.dir = e.dir, k.t = k.gone = 0, k.col = c;
            k.waves = 1 + std::floor(2.4f * w.pitch(u8(e.b)) + 0.5f), k.swing = strong ? 0.85f : 0.60f;
            k.owner = e.a & 1, k.side = side.split ? 2 : 0;
            break;
        }
        case Ev::Brush:
            d.push.add({{e.pos.x, e.pos.y, 2.2f, 1.5f}, {e.dir.x, e.dir.y, kBlob, 0}, {e.dir.x * 3.2f, e.dir.y * 3.2f, 0, 0}});
            if (e.w > 0.5f) ring(w.p[e.a & 1].pos, 2.4f, 0.22f, rgb(pal[1].acc[1]), 1, 0.08f);
            strike_[e.a & 1] = e.w > 0.5f ? 1.0f : 0.7f;
            sparks(d, ground(e.pos, 0.6f), 6, 7, ours(pal[1], 1), rgb(pal[1].acc[1]), 1, kDrop, 0.06f, 0.6f, 0.5f, {e.dir.x, 0.35f, e.dir.y});
            break;
        case Ev::Hit:
            if (mine && Foe(e.a) != Foe::Crackle) sparks(d, ground(e.pos, 0.6f + e.w), e.v > 2 ? 9 : 4, 8, foeHeart(P, sd), white, e.side, sd ? kDrop : kSpark, 0.035f, 0.35f, 0.7f, ground(norm(e.dir), 0.6f));
            break;
        case Ev::Kill: {
            if (Foe(e.a) == Foe::Crackle) {  // hundreds of these: each a small spark, a drop of light in the liquid (never of its own colour: the next one has to stand out from it)
                const V3 c = lerp(rgb(P.foe[0]), rgb(P.foe[1]), 0.4f * float((e.b >> 4) % 3)), at = ground(e.pos, 0.45f + e.w), pool = rgb(P.acc[(e.b >> 4) & 1]);
                if (!mine) break;
                sparks(d, at, 16, 9, c, white, e.side, sd ? kDrop : kSpark, sd ? 0.060f : 0.038f, 0.55f);
                inked_ += 0.5f;  // (what they pour out is shared: however many fall, the floor stays readable)
                if (inked_ < 3) ink(d, e.pos, 0.95f, pool, 0.60f / (1 + 0.5f * inked_)), push(d, e.pos, 2.0f, 5);
                if (popped_ < 6) glow(at, 0.95f, 0.11f, lerp(c, white, 0.35f) * (sd ? 0.9f : 1.5f), e.side);
                if ((popped_ & 3) == 0) thump(d, e.pos, 0.8f, -2.6f);
                ++popped_;
                break;
            }
            const FoeLook& L = kLook[e.a];
            const V3 c = foeBody(P, e.a), c2 = foeHeart(P, sd);
            const float r = maxv(e.v, 0.4f);
            const V3 at = ground(e.pos, L.y + 0.4f + e.w);
            sparks(d, at, int(60 + 130 * r), 9 + 7 * r, c, white, e.side, sd ? kDrop : kSpark, sd ? 0.075f : 0.042f, 0.75f);
            sparks(d, at, int(18 * r), 4, c2, c, e.side, kDust, 0.05f, 2.4f);
            ink(d, e.pos, 1.1f + 1.5f * r, rgb(P.acc[e.a & 1]), 0.80f + 0.35f * r);
            push(d, e.pos, 2.4f + 2.4f * r, 7 + 6 * r);
            thump(d, e.pos, 0.9f + 0.8f * r, -3.2f - 3.0f * r);
            ring(e.pos, 1.5f + 2.2f * r, 0.32f, c * (sd ? 1.0f : 1.8f), e.side);
            glow(at, 1.1f + 1.5f * r, 0.14f, lerp(c, white, 0.45f) * (sd ? 0.9f : 1.8f), e.side);
            if (r > 1.4f) shake = maxv(shake, 0.5f), shock[0] = {e.pos.x, e.pos.y, 0.5f, 0.8f};
            break;
        }
        case Ev::Pop:
            if (Foe(e.a) == Foe::Crackle) {
                if (mine && popped_++ < 40) sparks(d, ground(e.pos, 0.5f), 9, 5, rgb(P.acc[e.pos.x > 0 ? 0 : 1]), white, e.side, sd ? kDrop : kSpark, 0.045f, 0.7f);
                break;
            }
            sparks(d, ground(e.pos, 0.6f), 26, 6, foeBody(P, e.a), white, e.side, sd ? kDrop : kSpark, 0.045f, 0.6f);
            ink(d, e.pos, 1.4f, rgb(P.acc[e.a & 1]), 0.5f);
            break;
        case Ev::Clear: sparks(d, ground(e.pos, 0.6f), 7, 4, danger, white, e.side, kDust, 0.045f, 0.7f); break;
        case Ev::Play: {  // the needle played it
            ring(e.pos, 1.3f + 1.6f * e.w, 0.42f, foeHeart(P, sd) * (sd ? 0.9f : 1.2f), e.side, 0.08f);
            thump(d, e.pos, 0.8f, 1.6f);
            break;
        }
        case Ev::Spawn:
            ring(e.pos, 1.2f + e.w, 0.55f, rgb(P.foe[0]) * (sd ? 0.8f : 0.9f), e.side, 0.08f);
            break;
        case Ev::Flip: {
            if (e.a != me) {  // my partner's: they come, or they go
                const V3 c = rgb(pal[e.b].acc[1]);
                ring(e.pos, e.v * 0.8f, 0.6f, c * (side.side ? 0.9f : 1.8f), 2, 0.07f);
                sparks(d, ground(e.pos, 0.5f), 220, 15, c, white, 2, kSpark, 0.05f, 0.8f, 3);
                push(d, e.pos, e.v, 18), thump(d, e.pos, 2, -9);
                break;
            }
            if (!told) turn(e.pos, e.b);
            told = false;
            const V3 c = rgb(pal[e.b].acc[1]);
            sparks(d, ground(e.pos, 0.5f), e.w > 0.5f ? 900 : 520, 24, c, white, 2, kSpark, 0.05f, 0.9f, 3);
            sparks(d, ground(e.pos, 0.5f), 160, 12, rgb(pal[e.b].acc[0]), rgb(pal[e.b].acc[2]), 2, e.b ? kDrop : kEmber, 0.08f, 1.2f);
            push(d, e.pos, e.v * 1.4f, 34);
            thump(d, e.pos, 2.4f, -15);
            ink(d, e.pos, 2.4f, rgb(pal[e.b].acc[e.b ? 1 : 3]), 0.6f);
            punch = maxv(punch, 0.7f), split = maxv(split, 0.012f), shake = maxv(shake, 0.45f);
            shock[1] = {e.pos.x, e.pos.y, 0.4f, 1.6f};
            if (e.w > 0.5f) ring(e.pos, e.v, 0.6f, white * 2.0f, 2, 0.05f), ring(e.pos, e.v * 1.25f, 0.8f, c * 1.5f, 2, 0.04f);
            break;
        }
        case Ev::Hurt:
        case Ev::Down:
            hurt = 1, shake = maxv(shake, 1.3f), split = 0.05f, punch = 0.6f;
            sparks(d, ground(e.pos, 0.7f), 420, 20, danger, white, 2, kSpark, 0.05f, 0.9f);
            push(d, e.pos, 9, 30);
            thump(d, e.pos, 3, -16);
            ring(e.pos, 6.5f, 0.5f, danger * 1.8f, 2, 0.08f);
            shock[2] = {e.pos.x, e.pos.y, 0.4f, 1.8f};
            break;
        case Ev::Loot: glow(ground(e.pos, 0.6f), 0.8f, 0.13f, gift(side.side) * (side.side ? 1.0f : 1.5f), 2); break;
        case Ev::Level:
            ring(e.pos, 3.4f, 0.45f, own * (side.side ? 1.0f : 1.7f), 2, 0.09f), ring(e.pos, 5.2f, 0.65f, rgb(P.acc[1]) * (side.side ? 0.9f : 1.5f), 2, 0.05f);
            sparks(d, ground(e.pos, 0.6f), 200, 9, own, white, 2, kEmber, 0.055f, 1.2f, 0.8f);
            thump(d, e.pos, 1.6f, -7);
            break;
        case Ev::Choice:
            for (const V2& at : w.trio[e.a].at) thump(d, at, 1.4f, -8), push(d, at, 4, 10);
            break;
        case Ev::Taken: {
            const V3 c = cutColour(e.b);
            ring(e.pos, 5.5f, 0.6f, c * (side.side ? 1.0f : 2.0f), 2, 0.08f), ring(e.pos, 8.0f, 0.8f, white * (side.side ? 0.8f : 1.4f), 2, 0.04f);
            sparks(d, ground(e.pos, 0.6f), 420, 15, c, white, 2, kSpark, 0.055f, 1.0f, 2);
            sparks(d, ground(e.pos, 0.6f), 120, 7, c, white, 2, kConfetti, 0.10f, 2.0f, 2);
            ink(d, e.pos, 2.2f, c, 0.7f), push(d, e.pos, 7, 14), thump(d, e.pos, 2.4f, -13);
            punch = maxv(punch, 0.45f), shock[2] = {e.pos.x, e.pos.y, 0.4f, 1.1f};
            if (e.b >= sim::kMashAt) {  // two records in one
                flash = maxv(flash, 0.5f), shake = maxv(shake, 1.1f), punch = 1.0f, shock[1] = {e.pos.x, e.pos.y, -4, 1.8f};
                sparks(d, ground(e.pos, 0.6f), 1100, 26, c, white, 2, kSpark, 0.06f, 1.3f, 3);
                for (int i = 0; i < 3; ++i) ring(e.pos, 9.0f + 4.0f * float(i), 0.7f + 0.2f * float(i), c * (side.side ? 1.0f : 2.2f), 2, 0.05f);
                cannons(d, pal, 90);
            }
            break;
        }
        case Ev::Crowd: cheer = maxv(cheer, e.v > 0.5f ? 1.0f : 0.45f); break;
        case Ev::Cell:
        case Ev::HypeFull:
            ring(e.pos, 4.5f, 0.6f, own * (side.side ? 1.0f : 1.6f), 2, 0.07f);
            sparks(d, ground(e.pos, 0.6f), 160, 8, own, white, 2, kEmber, 0.055f, 1.3f);
            break;
        case Ev::BuildStart:
            break;
        case Ev::DropStart: {
            side.split = true;
            splitIn = splitOut = 0;
            const float a = w.p[w.dropBy].ang;
            side.normal = {std::sin(a) * 0.35f + 0.94f, std::cos(a) * 0.1f + 0.2f};
            side.normal = norm(side.normal);
            flash = 1, shake = 2.0f, punch = 1.4f, split = 0.05f;
            shock[0] = {e.pos.x, e.pos.y, 0.5f, 3.2f}, shock[1] = {e.pos.x, e.pos.y, -4, 2.2f};
            push(d, e.pos, 30, 60);
            thump(d, e.pos, 5, -34);
            for (int i = 0; i < 3; ++i) sparks(d, ground(e.pos, 0.6f), 1400, 34, rgb(pal[0].acc[i]), white, 2, kSpark, 0.055f, 1.3f);
            cannons(d, pal, 230);
            break;
        }
        case Ev::DropEnd:
            flash = 0.7f, shake = 1.2f, punch = 0.8f, split = 0.03f;
            shock[0] = {e.pos.x, e.pos.y, 0.5f, 2.2f};
            push(d, e.pos, 20, 44);
            thump(d, e.pos, 4, -22);
            sparks(d, ground(e.pos, 0.6f), 1200, 28, own, white, 2, kSpark, 0.05f, 1.1f, 3);
            break;
        case Ev::SingleIn: {
            const V3 c = singleColour(e.b, side.side);
            ring(e.pos, 4.5f, 0.7f, gift(side.side) * (side.side ? 1.0f : 1.6f), 2, 0.06f), sparks(d, ground(e.pos, 0.6f), 160, 8, c, white, 2, kEmber, 0.06f, 1.4f);
            thump(d, e.pos, 1.8f, -10);
            break;
        }
        case Ev::Single: {
            const V3 c = singleColour(e.b, side.side);
            for (int i = 0; i < 3; ++i) ring(e.pos, 5.0f + 3.5f * float(i), 0.5f + 0.18f * float(i), gift(side.side) * (side.side ? 1.0f : 1.6f), 2, 0.05f);  // (gold, as all that is given: some singles have an enemy's colour)
            sparks(d, ground(e.pos, 0.6f), 600, 20, c, white, 2, kSpark, 0.055f, 1.1f, 3), sparks(d, ground(e.pos, 0.6f), 160, 11, c, white, 2, kConfetti, 0.12f, 2.2f, 2);
            ink(d, e.pos, 2.6f, c, 0.7f), push(d, e.pos, 10, 16), thump(d, e.pos, 3, -17);
            punch = maxv(punch, 0.6f), flash = maxv(flash, 0.22f), shock[2] = {e.pos.x, e.pos.y, 0.4f, 1.4f};
            break;
        }
        case Ev::Blast: {
            if (e.a == 6) {  // FIREWORKS: small and many
                const V3 c = kWheel[1 + e.b % 6];
                if (!mine) break;
                sparks(d, ground(e.pos, 0.6f), 40, 12, c, white, e.side, sd ? kDrop : kSpark, 0.050f, 0.65f, 3);
                glow(ground(e.pos, 0.6f), 2.3f, 0.16f, lerp(c, white, 0.35f) * (sd ? 1.0f : 2.4f), e.side), ring(e.pos, 2.1f, 0.26f, c * (sd ? 1.0f : 1.9f), e.side, 0.10f);
                ink(d, e.pos, 1.7f, c, 0.7f), push(d, e.pos, 3.5f, 9);
                break;
            }
            if (e.a == 7) {  // BLACK HOLE lets go
                flash = maxv(flash, 0.45f), shake = maxv(shake, 1.5f), punch = maxv(punch, 0.9f), shock[0] = {e.pos.x, e.pos.y, 0.5f, 2.8f};
                for (int i = 0; i < 3; ++i) sparks(d, ground(e.pos, 0.8f), 700, 30, rgb(P.acc[i]), white, 2, sd ? kDrop : kSpark, 0.055f, 1.2f, 3), ring(e.pos, 9.0f + 4.0f * float(i), 0.6f + 0.2f * float(i), lerp(rgb(P.acc[i]), white, 0.4f) * (sd ? 1.0f : 2.0f), 2, 0.05f);
                ink(d, e.pos, 6, rgb(P.acc[0]), 1.4f), push(d, e.pos, 22, 60), thump(d, e.pos, 5, -30);
                break;
            }
            const bool ours = e.w > 0.5f;
            if (e.a == 5 && !finale_) {  // the headliner goes
                finale_ = true;
                flash = 1.1f, shake = 2.6f, punch = 1.6f, split = 0.06f;
                shock[0] = {e.pos.x, e.pos.y, 0.5f, 3.6f}, shock[1] = {e.pos.x, e.pos.y, -5, 2.6f}, shock[2] = {e.pos.x, e.pos.y, -11, 1.8f};
                for (int i = 0; i < 3; ++i) {
                    sparks(d, ground(e.pos, 2.5f), 2200, 38, rgb(pal[side.side].acc[i]), white, 2, sd ? kDrop : kSpark, 0.065f, 1.8f, 3);
                    ring(e.pos, 14.0f + 8.0f * float(i), 0.7f + 0.25f * float(i), lerp(rgb(pal[side.side].acc[i]), white, 0.3f) * (side.side ? 1.0f : 2.0f), 2, 0.05f);
                }
                ink(d, e.pos, 9, rgb(pal[side.side].acc[0]), 1.4f);
                push(d, e.pos, 32, 70), thump(d, e.pos, 7, -36);
                cannons(d, pal, 380);
            }
            const V3 c = ours ? (e.a == 2 || e.a == 3 ? rgb(pal[1].acc[1]) : (e.a >= 4 ? rgb(P.acc[rng_.i(3)]) : own)) : danger;
            sparks(d, ground(e.pos, 0.4f), int(70 * e.v), 5 + 4 * e.v, c, white, e.side, (e.a == 2 || e.a == 3) ? kDrop : kSpark, 0.055f, 0.8f);
            ink(d, e.pos, e.v * 1.25f, c, e.a == 3 ? 2.0f : 1.0f);
            push(d, e.pos, e.v * 2.0f, 9 + 3 * e.v);
            thump(d, e.pos, e.v * 0.55f, -5 - 2 * e.v);
            ring(e.pos, e.v * 1.15f, 0.38f, c * (sd ? 1.0f : 2.0f), e.side, 0.12f);
            glow(ground(e.pos, 0.5f), e.v * 1.4f, 0.2f, lerp(c, white, 0.35f) * (sd ? 1.0f : 2.2f), e.side);
            if (mine) shake = maxv(shake, minv(0.18f * e.v, 1.0f));
            if (e.v > 3.3f) shock[0] = {e.pos.x, e.pos.y, 0.4f, 1.0f};
            break;
        }
        case Ev::Ring:
            if (e.a == 1) {
                const V3 c = e.b == 2 ? rgb(P.acc[1]) : (e.b == 3 ? white : own);
                ring(e.pos, e.w, e.b == 2 ? 0.6f : 0.35f, c * (side.side ? 0.8f : 1.1f), e.side, e.b == 3 ? 0.12f : 0.06f), push(d, e.pos, e.w * 1.2f, 9);
                if (e.b == 2) thump(d, e.pos, 2.2f, -6);
            }
            else thump(d, e.pos, 1.6f, -12), push(d, e.pos, 7, 18);
            break;
        case Ev::Laser: {
            Fx& f = fx_[fxAt_ = (fxAt_ + 1) % countOf(fx_)];
            f = Fx{};
            f.kind = 4, f.side = 0, f.pos = ground(e.pos, 0.55f), f.to = ground(e.dir, 0.55f), f.col = rgb(pal[0].acc[3]), f.dur = 0.22f, f.size = e.v;
            const V2 dr = norm(e.dir - e.pos);
            for (int i = 1; i < 6; ++i) d.push.add({{e.pos.x + dr.x * 5 * float(i), e.pos.y + dr.y * 5 * float(i), 3.5f, 1.2f}, {dr.x, dr.y, kBlob, 0}, {dr.x * 12, dr.y * 12, 0, 0}});
            shake = maxv(shake, 0.22f);
            break;
        }
        case Ev::Zap: {
            Fx& f = fx_[fxAt_ = (fxAt_ + 1) % countOf(fx_)];
            f = Fx{};
            f.kind = 3, f.side = e.side, f.pos = ground(e.pos, 0.6f), f.to = ground(e.dir, 0.6f), f.col = e.v > 0.5f ? singleColour(int(sim::Single::Lightning), sd) * 1.4f : (sd ? rgb(P.acc[1]) : ours(P, 0)), f.dur = e.v > 0.5f ? 0.30f : 0.16f, f.size = e.v > 0.5f ? 0.13f : 0.07f;
            if (e.v > 0.5f) glow(ground(e.dir, 0.6f), 2.0f, 0.2f, singleColour(int(sim::Single::Lightning), sd) * 1.6f, e.side);
            break;
        }
        case Ev::Slam: {
            const float k = e.v;
            thump(d, e.pos, 0.7f + k * 0.55f, -4 - 3.5f * k);
            push(d, e.pos, 2 + k * 1.8f, 5 + 5 * k);
            sparks(d, ground(e.pos, 0.2f), int(24 * k), 4 + 3 * k, rgb(P.acc[0]), white, e.side, sd ? kDrop : kSpark, 0.045f, 0.6f, 3);
            if (e.a >= 200) ring(e.pos, 3 + k * 1.4f, 0.4f, white * 1.2f, 2, 0.07f), shake = maxv(shake, 0.35f * k * 0.5f);
            break;
        }
        case Ev::Dash: if (e.v > 0.5f) push(d, e.pos, 3, 14), thump(d, e.pos, 1.2f, -7); break;
        case Ev::Teleport:
            sparks(d, ground(e.pos, 0.6f), 40, 5, rgb(P.foe[0]), white, e.side, kDust, 0.05f, 0.6f);
            ring(e.pos, 1.5f, 0.25f, rgb(P.foe[0]) * (sd ? 0.9f : 1.2f), e.side, 0.12f);
            break;
        case Ev::Toss: thump(d, e.pos, 3, -9); break;
        case Ev::Land: thump(d, e.pos, 0.6f + 0.5f * e.v, -4.5f), ring(e.pos, 1.1f + e.v, 0.28f, rgb(P.foe[0]) * (sd ? 0.7f : 0.9f), e.side, 0.09f); break;
        case Ev::BossIn: shake = 0.8f; break;
        case Ev::BossPhase:
            shake = 1.4f, punch = 0.9f, split = 0.03f, flash = 0.35f;
            shock[2] = {e.pos.x, e.pos.y, 0.5f, 2.0f};
            sparks(d, ground(e.pos, 2), 700, 22, danger, white, 2, kSpark, 0.055f, 1.1f);
            push(d, e.pos, 14, 34);
            thump(d, e.pos, 4, -18);
            break;
        case Ev::BossPart:
            shake = 1.0f, split = 0.02f;
            sparks(d, ground(e.pos, 1.5f), 500, 18, rgb(P.foe[0]), white, 2, kSpark, 0.055f, 1.2f);
            ink(d, e.pos, 4, rgb(P.acc[1]), 1.6f), push(d, e.pos, 9, 26);
            break;
        case Ev::BossHurt:
            if (e.b) sparks(d, ground(e.pos, 0.8f + e.w * 0.5f), 7, 9, rgb(P.foe[0]), white, 2, kSpark, 0.04f, 0.4f);
            else sparks(d, ground(e.pos, 0.8f), 2, 5, white * 0.6f, white, 2, kSpark, 0.03f, 0.25f);
            break;
        case Ev::BossDead:
            shake = 2.4f, punch = 1.5f, flash = 1, split = 0.06f;
            shock[0] = {e.pos.x, e.pos.y, 0.5f, 3.5f};
            for (int i = 0; i < 3; ++i) sparks(d, ground(e.pos, 2), 1500, 32, rgb(pal[0].acc[i]), white, 2, kSpark, 0.06f, 1.6f);
            push(d, e.pos, 30, 60), thump(d, e.pos, 6, -34);
            break;
        case Ev::SideFlood:
            if (e.a == 1) shake = 1.2f, flash = maxv(flash, 0.5f), thump(d, {0, 0}, 8, -26);
            break;
        case Ev::Revive:
            for (int i = 0; i < 3; ++i) ring(e.pos, 3.0f + 2.5f * float(i), 0.5f + 0.2f * float(i), own * (side.side ? 1.0f : 1.7f), 2, 0.06f);
            sparks(d, ground(e.pos, 0.6f), 500, 14, own, white, 2, kEmber, 0.07f, 1.5f);
            push(d, e.pos, 9, 22);
            break;
        case Ev::Together: {  // both flipped on one beat
            flash = maxv(flash, 0.5f), shake = maxv(shake, 1.2f), punch = maxv(punch, 0.9f);
            for (int i = 0; i < 2; ++i) {
                const V2 at = w.p[i].pos;
                ring(at, 12, 0.7f, white * (side.side ? 1.0f : 2.2f), 2, 0.05f), ring(at, 15, 0.9f, rgb(pal[side.side].acc[i]) * 1.5f, 2, 0.05f);
                sparks(d, ground(at, 0.6f), 900, 26, rgb(pal[0].acc[i]), white, 2, kSpark, 0.055f, 1.2f, 3);
                push(d, at, 16, 40), thump(d, at, 4, -20);
                shock[i] = {at.x, at.y, 0.5f, 2.2f};
            }
            Fx& f = fx_[fxAt_ = (fxAt_ + 1) % countOf(fx_)];
            f = Fx{};
            f.kind = 3, f.side = 2, f.pos = ground(w.p[0].pos, 0.8f), f.to = ground(w.p[1].pos, 0.8f), f.col = {1.2f, 1.2f, 1.4f}, f.dur = 0.5f, f.size = 0.16f;
            break;
        }
        case Ev::Pickup: glow(ground(e.pos, 0.6f), 2.2f, 0.25f, own * 2.0f, 2); break;
        default: break;
    }
}

void Eye::update(float dt) {
    popped_ = 0, inked_ = maxv(0.0f, inked_ - 9 * dt);
    for (Fx& f : fx_)
        if (f.t < f.dur) f.t += dt;
    for (Pluck& k : pluck_) k.t += dt, k.gone += dt;
    for (float& v : strike_) v = damp(v, 0, 9, dt);
    shake = damp(shake, 0, 5.5f, dt), punch = damp(punch, 0, 6.5f, dt), split = damp(split, 0, 5.0f, dt), flash = damp(flash, 0, 4.2f, dt), hurt = damp(hurt, 0, 2.2f, dt), cheer = damp(cheer, 0, 3.0f, dt);
    if (side.wave) {  // the flip rolls out faster and faster, over the edge and up the sky
        side.radius += (16 + side.radius * 3.4f) * dt;
        side.glow = 1 - smooth(60, 150, side.radius);
        if (side.radius > 190) side.wave = false;
    }
    for (V4& s : shock)
        if (s.w > 0) {
            s.z += (s.z < 0 ? 14.0f : 34.0f) * dt;
            if (s.z > 0) s.w = s.w * std::exp(-3.6f * dt);
            if (s.w < 0.02f || s.z > 60) s = V4{};
        }
    if (side.split) {
        // The other world storms in from beyond the sky, stops in the middle, and is swept out again when the drop is over.
        splitIn = minv(splitIn + dt * 2.0f, 1.0f);
        if (splitOut > 0) splitOut += dt * 1.5f;
        const float far = 1 - splitIn;
        side.offset = 175 * (far * far * far + splitOut * splitOut * splitOut);
        side.height = 1.2f + 2.2f * splitIn;
        if (splitOut >= 1) side.split = false, splitOut = 0;
    }
}

// ---- What is there ------------------------------------------------------------------------------------------------------------------------

#if defined(RV_DEV)
namespace {
// For tools/who_is_who.py: where in the picture everything stands (its place 0..1, its radius in picture heights).
struct Roll {
    const FrameU* f = nullptr;
    float up = 0;
    static bool wanted() {
        static const bool on = std::getenv("RV_WHO") != nullptr;
        return on;
    }
    void begin(const FrameU& fr) {
        if (!wanted()) return;
        f = &fr;
        const float a = mul(fr.vp, V4{1, 0, 0, 0}).y, b = mul(fr.vp, V4{0, 1, 0, 0}).y, c = mul(fr.vp, V4{0, 0, 1, 0}).y;
        up = std::sqrt(a * a + b * b + c * c) * 0.5f;
        std::printf("WHO frame\n");
    }
    void say(char kind, int type, V3 p, float r) const {
        if (!f) return;
        const float dx = p.x - f->focus.x, dz = p.z - f->focus.z, d = maxv(std::sqrt(dx * dx + dz * dz) - 5, 0.0f);
        const V4 c = mul(f->vp, V4{p.x, p.y - f->focus.w * d * d, p.z, 1});
        if (c.w > 1) std::printf("WHO %c %d %.4f %.4f %.4f\n", kind, type, double(c.x / c.w * 0.5f + 0.5f), double(c.y / c.w * 0.5f + 0.5f), double(r * up / c.w));
    }
};
}  // namespace
#define RV_WHO(kind, type, at, r) roll.say(kind, type, at, r)
#else
#define RV_WHO(kind, type, at, r) (void)0
#endif

void Eye::draw(const sim::World& w, DrawList& d, FrameU& f, const SideState& s, const MusicState& m, float ahead, float time, int who) {
    me = who;
    const SidePal* pal = f.side;
    const float beatPh = float(fract(m.beats)), kickSq = 1 + 0.16f * m.kick, pulse = std::exp(-beatPh * 5.5f);  // pulse: the beat itself
    const bool cutAll = s.wave || s.split;
    const float lead = ahead * sim::kDt;
    const sim::Player& P0 = w.p[who];
    // Which world a point of the record shows: a drop has both, a flip rolls the new one out from the ship.
    auto worldAt = [&](V2 p) { return s.split ? s.side ^ int(dot(p, s.normal) > s.offset) : (s.wave && len(p - s.centre) > s.radius ? s.side ^ 1 : s.side); };
#if defined(RV_DEV)
    Roll roll;
    roll.begin(f);
#endif

    auto mesh = [&](Mdl md, V3 p, V4 rot, float sc, int sd, V3 shell, V3 heart, float glow, float white, float squash, float presence, float ghost) {
        Inst I;
        I.pos = v4(p, sc), I.rot = rot, I.colA = v4(shell, glow), I.colB = v4(heart, white), I.misc = {float(sd), presence, squash, ghost};
        const bool here = sd == 2 || s.split || sd == s.side;
        int pass;
        if (cutAll && sd != 2) pass = ghost > 0.02f ? 3 : 1;
        else if (here) pass = presence < 0.999f ? 1 : 0;
        else pass = 2;
        if (pass == 2 && ghost < 0.02f) return;
        d.mesh.add({md, u8(pass), I});
    };
    auto light = [&](V2 p, float r, V3 c, float shade) { d.light.add({{p.x, p.y, r, r}, {1, 0, kLight, 0}, v4(c, shade)}); };

    if (finale_ && w.phase != sim::Phase::Boss && w.phase != sim::Phase::RunOut && w.phase != sim::Phase::Over) finale_ = false;
    if (const int b = int(std::floor(m.beats * 2)); finale_ && b != partyBeat_) {
        partyBeat_ = b;
        firework(d, pal);
        if ((b & 1) == 0) firework(d, pal);
    }

    // ---- The swarm: lights that dance in figures. Their colour runs along the figure, and on every beat a flash goes round it. ----
    const float climb = w.rising ? float(sat((m.beats - w.riseFrom) / 16)) : (w.building ? 1.0f : 0.0f);
    auto crackle = [&](const sim::Enemy& e) {
        const int sd = e.side & 1, hue = (e.flags >> 4) % 3;
        const bool here = sd == s.side || s.split, seen = here || cutAll;
        const float up = 1 - sat(e.birth);
        if (up <= 0.01f) return;
        const sim::Flock* F = e.link >= 0 ? &w.flock[e.link] : nullptr;
        const SidePal& P = pal[sd];
        const V2 at = e.pos + e.vel * (lead * (here ? 1.0f : 0.25f) * (F ? 1.0f : w.surge));
        const V3 c = lerp(rgb(P.foe[0]), rgb(P.foe[1]), 0.30f * float(hue) + 0.30f + 0.30f * std::sin(kTau * e.k * 2 + float(m.beats) * kPi * 0.25f));
        if (!seen) {  // on the other side: only a glimmer
            d.sprites.add({v4(ground(at, 0.3f), 0.18f), v4(c * 0.22f, 0.18f), {kGlow, 0, 0, 2}});
            return;
        }
        const bool rim = F && F->shape == sim::Shape::Rim;
        const float run = std::exp(-6.0f * float(fract(m.beats - double(e.k) * 2))), dive = !F && e.state ? 1.0f : (F && F->shape == sim::Shape::Spear && fract(F->t * 0.25f) < 0.25f ? 0.6f : 0.0f);  // it aims, or it comes
        float y = 0.42f + 0.14f * std::sin(float(m.beats) * kPi + e.k * 25 + float(e.id & 7)) + e.y, sc = 0.92f + 0.30f * run, white = 0.30f * run * run, glow = 0.9f + 1.6f * run + 1.8f * dive;
        if (rim) {  // they tremble, higher and brighter, until the beat drops
            const float row = float(e.link & 1);
            y += 0.5f + 1.3f * row + 2.2f * climb * climb * (0.6f + 0.4f * std::sin(kTau * 6 * e.k + float(m.beats) * kPi)) + 0.10f * climb * std::sin(time * 43 + float(e.id));
            sc += 0.35f + 0.55f * climb, glow += 0.8f + 2.8f * climb * climb, white = maxv(white, 0.55f * climb * climb * climb);
        }
        const V2 way = len2(e.vel) > 0.3f && !(e.state == 2 && !F) ? e.vel : e.dir;
        if (e.state == 2 && !F) y += 0.05f * std::sin(time * 60 + float(e.id)), sc += 0.22f;
        V4 rot = quatMul(quatYaw(angleOf(way)), quatAxis({1, 0, 0}, time * 3 + float(e.id)));
        if (e.y > 0.05f) rot = quatMul(rot, quatAxis({0.7f, 0, 0.7f}, e.spin));
        y -= (1 - easeOutCubic(up)) * 0.9f;
        const V3 heart = dive > 0 ? lerp(c, rgb(P.danger), 0.80f * minv(dive * 1.2f, 1.0f)) : (sd ? c : lerp(c, V3{1, 1, 1}, 0.18f * run)), shell = dive > 0 ? lerp(c, heart, 0.5f) : c;
        mesh(Mdl::Crackle, ground(at, y), rot, sc, sd, shell, heart, glow, white, -1, sat(up * 1.3f), 0);
        if (up > 0.9f && worldAt(at) == sd) RV_WHO('F', int(Foe::Crackle), ground(at, y), 0.36f * sc);
        if (dive > 0 || climb > 0) d.sprites.add({v4(ground(at, y), (sd ? 0.46f : 0.60f) * sc), v4(heart * ((sd ? 0.40f : 0.25f) * glow * up), (sd ? 0.30f : 0.15f) * up), {kGlow, 0, 0.3f, cutAll ? float(sd) : 2.0f}});  // (only then does it shine: a halo would blur its outline)
        light(at, 1.35f, c * ((sd ? 0.02f : 0.05f) * up), (1.5f - 0.8f * sat(e.y)) * up);  // a calm, dark place on the floor under it
        if (((e.id + u32(time * 30)) & 31) == 0) d.pourDye({{at.x, at.y, 0.55f, 0.55f}, {1, 0, kBlob, 0}, v4(rgb(P.acc[hue & 1]) * 0.35f, 0)});
    };
    for (const sim::Flock& q : w.flock) {  // a figure lights the floor it dances over, and stirs the liquid
        if (!q.on || !(q.side == s.side || cutAll)) continue;
        const V3 c = rgb(pal[q.side].acc[q.hue & 1]) * 0.45f;
        const float k = float(q.left) / float(maxv(int(q.n), 1));
        if (q.shape == sim::Shape::Wave) {
            const V2 n = perp(q.dir);
            d.light.add({{q.at.x, q.at.y, q.r * 0.5f, 2.6f}, {n.x, n.y, kLine, 0}, v4(c * ((q.side ? 0.10f : 0.42f) * k), 0)});
            for (int j = -2; j <= 2; ++j) d.pourPush({{q.at.x + n.x * q.r * 0.2f * float(j), q.at.y + n.y * q.r * 0.2f * float(j), 2.6f, 1.6f}, {q.dir.x, q.dir.y, kBlob, 0}, {q.dir.x * 1.6f, q.dir.y * 1.6f, 0, 0}});
        } else if (q.shape == sim::Shape::Rim) {
            d.light.add({{0, 0, 25, 25}, {1, 0, kRingS, 0.93f}, v4(c * ((q.side ? 0.15f : 0.7f) * climb), 0)});
        } else if (q.shape == sim::Shape::Figure || q.shape == sim::Shape::Galaxy) {
            light(q.at, q.r + 2.5f, c * ((q.side ? 0.07f : 0.30f) * k * (1 + 0.5f * pulse)), 0);
        }
    }

    // ---- Enemies ----
    for (int i = 0; i < w.enemies; ++i) {
        const sim::Enemy& e = w.e[i];
        if (!e.on) continue;
        if (e.type == Foe::Crackle) {
            crackle(e);
            continue;
        }
        const FoeLook& L = kLook[int(e.type)];
        const sim::FoeDef& D = sim::kFoe[int(e.type)];
        const int sd = e.side;
        const SidePal& P = pal[sd == 1 ? 1 : (sd == 2 ? s.side : 0)];
        const bool here = sd == 2 || sd == s.side || s.split;
        const float up = 1 - sat(e.birth);                       // rising out of the groove
        const float leap = e.type == Foe::Tick || e.type == Foe::Kick || e.type == Foe::Clap || e.type == Foe::Note || e.type == Foe::Siren || e.type == Foe::Glitch ? 1.0f : w.surge;
        const V2 at = e.pos + e.vel * (lead * leap * (here ? 1.0f : 0.25f));
        V3 heart = foeHeart(P, sd == 1 ? 1 : (sd == 2 ? s.side : 0)), shell = foeBody(P, int(e.type)) * clampv(L.pale, 0.75f, 1.05f);
        if (e.flags & sim::kRush) shell = lerp(rgb(P.foe[0]), rgb(P.foe[1]), 0.35f * float(e.id % 3));  // the drop's crowd
        float yaw = angleOf(e.dir), y = L.y + e.y, sq = kickSq, sc = L.scale, glow = 1, white = sat(e.flash) * 0.6f;
        V4 rot = quatYaw(yaw);
        const V2 toMe = P0.pos - at;
        // The needle has touched it: it swells and burns until the beat it fires on.
        const float aim = e.fireAt >= 0 && sim::kFoe[int(e.type)].plays && !w.dropping ? sat(1 - float(e.fireAt - m.beats) * 1.4f) : 0.0f;
        switch (e.type) {
            case Foe::Tick: {
                const float hop = beatPh < 0.5f ? std::sin(beatPh * kTau) : 0;
                y += 0.75f * hop * (e.stun > 0 ? 0.0f : 1.0f);
                sq = 1 + 0.32f * hop - 0.30f * std::exp(-std::fabs(beatPh - 0.52f) * 22);
                rot = quatYaw(angleOf(e.dir));
                break;
            }
            case Foe::Note:
                y += 0.14f * std::sin(time * 2.2f + e.k);
                rot = quatMul(quatYaw(kPi / 2 + 0.35f * std::sin(time * 0.9f + float(e.id))), quatAxis({1, 0, 0}, 0.25f * std::sin(time * 1.7f + float(e.id))));
                sc *= 1 + 0.55f * sat(e.flash);
                glow = 0.8f + 2.5f * e.flash;
                if (e.flags & sim::kElite) sc *= 1.25f;
                break;
            case Foe::Kick: {
                const float shiver = e.state == 1 ? 0.06f * std::sin(time * 60) * e.t : 0;
                rot = quatMul(quatYaw(angleOf(e.dir) + shiver), quatAxis({0, 0, 1}, e.state == 2 ? -0.30f : (e.state == 1 ? 0.22f * minv(e.t, 1.0f) : 0.05f * std::sin(time * 8))));
                glow = e.state == 1 ? 1 + 2.2f * e.t : (e.state == 2 ? 3.0f : 1.0f);
                if (e.state == 1 && here) {  // where it is going to run
                    const float k = sat(e.t / 2);
                    d.beams.add({v4(ground(at, 0.08f), 0.55f), v4(ground(at + e.dir * (13 * k + 1), 0.08f), 0.25f), v4(rgb(P.danger) * (sd ? 0.9f : 0.8f), 0.5f), {kCone, float(sd), 0, 0.4f}});
                }
                if (e.state == 2) d.pourPush({{at.x, at.y, 1.8f, 1.8f}, {1, 0, kBlob, 0}, {e.vel.x * 0.12f, e.vel.y * 0.12f, 0, 0}});
                break;
            }
            case Foe::Hat: rot = quatMul(quatYaw(e.spin), quatAxis({1, 0, 0}, 0.35f)); y += 0.2f * std::sin(time * 9 + float(e.id)); break;
            case Foe::Snare: rot = quatYaw(angleOf(toMe)); y += 0.10f * std::fabs(std::sin(float(m.beats) * kPi * 2)); break;
            case Foe::Wobble:
            case Foe::Wob2: {
                const float k = std::sin(float(m.beats) * kPi * 2 + float(e.id));
                sq = 1 + 0.22f * k;
                rot = quatYaw(angleOf(toMe) + 0.3f * std::sin(time * 2 + float(e.id)));
                break;
            }
            case Foe::Echo:
                rot = quatYaw(angleOf(e.vel));
                for (int k = 0; k < 3; ++k) mesh(L.m, ground(e.trail[k], y), rot, sc * (0.92f - 0.10f * float(k)), sd, shell, heart, 1, 0, -sq, up * (0.8f - 0.2f * float(k)), here ? 0.0f : 0.18f);
                break;
            case Foe::Chord:
                rot = quatMul(quatYaw(time * 1.2f + e.k), quatAxis({1, 0, 0}, 0.2f));
                if (e.link >= 0)
                    for (int k = i + 1; k < w.enemies; ++k) {
                        const sim::Enemy& o = w.e[k];
                        if (!o.on || o.type != Foe::Chord || o.link != e.link || o.birth > 0 || e.birth > 0) continue;
                        const bool live = e.age > 2 && o.age > 2;
                        const float gh = here ? 1.0f : 0.18f;
                        d.beams.add({v4(ground(at, 0.8f), live ? 0.17f : 0.05f), v4(ground(o.pos + o.vel * lead, 0.8f), live ? 0.17f : 0.05f), v4(rgb(P.danger) * ((live ? 2.0f : 0.7f) * gh * (sd ? 0.6f : 1.0f)), 0.9f * gh),
                                     {float(live ? kLethal : kLaser), float(here && !cutAll ? 2 : sd), 0, 0}});
                    }
                break;
            case Foe::Loop: rot = quatYaw(e.k + kPi); y += 0.15f * std::sin(time * 3 + e.k); break;
            case Foe::Siren: {
                float a = angleOf(toMe);
                for (const sim::Beam& b : w.beam)
                    if (b.on && b.owner == i) a = b.ang;
                mesh(Mdl::SirenHead, ground(at, 0.95f * sc * 0.8f + y), quatYaw(a), sc, sd, shell, heart, 1.2f + 2 * e.flash, white, -1, up, here ? 0.0f : 0.30f);
                rot = quatYaw(0);
                break;
            }
            case Foe::Clap: rot = quatYaw(angleOf(e.home - at)); y += e.state == 1 ? 0.25f * minv(e.t, 1.0f) : 0; glow = e.state == 1 ? 2.2f : 1.0f; break;
            case Foe::Sub: rot = quatYaw(angleOf(toMe)); sq = 1 + 0.10f * m.kick - 0.04f; glow = 1 + 2.5f * m.kick; break;
            case Foe::Glitch: {
                const u32 q = u32(m.beats * 8) * 31u + e.id;
                rot = quatYaw(std::floor(hashf(q) * 4) * kPi / 2);
                y += 0.12f * hashf(q + 7);
                break;
            }
            case Foe::ArpHead:
            case Foe::ArpBody: rot = quatMul(quatYaw(angleOf(e.dir)), quatAxis({1, 0, 0}, 0.25f * std::sin(float(m.beats) * kPi + float(e.id) * 0.8f))); y += 0.18f * std::sin(float(m.beats) * kPi * 2 - float(e.id) * 0.7f) + 0.12f; break;
            case Foe::Peak: rot = quatMul(quatYaw(time * 1.5f + float(e.id)), quatAxis({1, 0, 0}, time)); sc *= e.state == 1 ? 1 + 0.35f * e.t : 1; white = e.state == 1 ? 0.5f + 0.5f * std::sin(time * 40) : white; break;
            case Foe::Drone: rot = quatMul(quatYaw(time * 2), quatAxis({0, 0, 1}, clampv(e.vel.x * 0.04f, -0.4f, 0.4f))); y += 0.25f * std::sin(time * 3 + e.k * 9); break;
            case Foe::Phaser: rot = quatMul(quatYaw(e.spin), quatAxis({1, 0, 0}, time * 1.3f)); break;
            case Foe::Stereo: rot = quatYaw(e.spin); glow = (s.side ? e.hp2 : e.hp) > 0 ? 1.3f : 0.1f; break;
            case Foe::Mute:
                rot = quatYaw(time * 0.5f);
                d.floor.add({v4(ground(at, 0.05f), 4.6f), v4(sd ? rgb(P.acc[3]) * 0.5f : V3{0.10f, 0.10f, 0.14f}, 0.5f), {kFloorDisc, 0, 0, float(sd)}});
                d.floor.add({v4(ground(at, 0.07f), 4.6f), v4(rgb(P.foe[0]) * 0.8f, 0.8f), {kFloorRing, 0, 0.03f, float(sd)}});
                break;
            default: break;
        }
        glow += 2.6f * aim * aim, sc *= 1 + 0.16f * aim, white = maxv(white, 0.35f * aim * aim * aim);
        if (e.flags & sim::kGold) {  // a single is inside: gold, half again as large, a crown of light
            const V3 g{1.0f, 0.56f, 0.10f};
            shell = lerp(shell, g, 0.55f), heart = V3{1.0f, 0.74f, 0.25f}, sc *= 1.55f, glow = 2.0f + 1.4f * m.kick;
            if (here) {
                const float left = sat(e.hp / maxv(e.hpMax, 0.01f));
                d.floor.add({v4(ground(at, 0.08f), 2.5f + 0.25f * pulse), v4(g * (sd ? 0.9f : 1.7f), 0.9f), {kFloorRing, 0, 0.05f, float(sd)}});
                d.floor.add({v4(ground(at, 0.10f), 2.95f), v4(g * (sd ? 0.9f : 2.2f), 1), {kArc, -kPi / 2, minv(left, 0.999f), float(sd)}});
                d.beams.add({v4(ground(at, 0.2f), 0.55f), v4(ground(at, 8), 0.10f), v4(g * (sd ? 0.35f : 0.55f), 0.35f), {kCone, float(sd), 0.4f, 0.8f}});
                light(at, 7, g * (sd ? 0.12f : 0.8f), 0);
            }
        }
        if (e.y > 0.05f) rot = quatMul(rot, quatAxis({0.7f, 0, 0.7f}, e.spin));  // tumbling
        y -= (1 - easeOutCubic(up)) * 1.6f;
        mesh(L.m, ground(at, y), rot, sc, sd, shell, heart, glow, white, -sq, sat(up * 1.25f), here ? 0.0f : 0.35f);
        if (up > 0.9f && (sd == 2 || worldAt(at) == sd)) RV_WHO('F', int(e.type), ground(at, y + 0.5f * D.r * sq), D.r * 0.8f);
        if (here || cutAll) {
            // The floor goes dark and clear round it: there its outline is read. (Its own light on the floor would blur it.)
            light(at, D.r * 3.0f + 1.2f, shell * ((sd == 1 ? 0.02f : 0.06f) * glow * up), (2.2f - 0.9f * sat(e.y * 0.4f + (e.type == Foe::Drone ? 0.6f : 0.0f))) * up);
        }
    }

    // ---- The headliner ----
    if (w.boss.on) {
        const sim::Boss& B = w.boss;
        const SidePal& P = pal[s.side];
        const float dying = B.dead ? sat(B.dying / 6) : 0;
        for (int i = 0; i < B.parts; ++i) {
            const sim::BossPart& q = B.part[i];
            if (!q.on) continue;
            const int sd = q.side >= 2 ? 2 : q.side;
            const SidePal& Q = pal[sd == 2 ? s.side : sd];
            V3 shell = lerp(rgb(Q.body[0]) * 1.05f, rgb(Q.foe[0]), 0.70f), heart = q.open ? rgb(Q.danger) * (s.side ? 1.0f : 0.8f) : rgb(Q.foe[1]) * 0.5f;
            if (B.id == 7 || B.id == 8) heart = lerp(rgb(Q.foe[0]), rgb(Q.foe[1]), 0.5f * float(i % 3)) * (q.open ? 1.0f : 0.45f);  // an ensemble
            const float jit = dying * 0.35f;
            const V3 j{jit * std::sin(time * 71 + float(i)), jit * std::sin(time * 83), jit * std::cos(time * 67 + float(i) * 3)};
            const float white = (s.side ? 0.16f : 0.09f) * sat(q.flash) + dying * 0.5f * (0.5f + 0.5f * std::sin(time * 30)), glow = (q.open ? 1.5f : 0.6f) + 1.2f * m.kick;
            const float gh = 0.6f;
            const V3 at = ground(q.pos, q.y) + j;
            const V4 yaw = quatYaw(q.ang);
            auto put = [&](Mdl md, V3 p, V4 r, float sc, float g2 = 1, float sq2 = 1) { mesh(md, p, r, sc, sd, shell, heart, glow * g2, white, -10 - sq2, 1 - dying * 0.0f, gh); };
            light(q.pos, q.r * 3.4f, heart * 0.8f, 1.6f / (1 + q.y * 0.25f));
            switch (B.id) {
                case 0:
                    if (q.kind == 0) put(Mdl::Mask, at, quatMul(yaw, quatAxis({0, 0, 1}, -0.32f + 0.10f * std::sin(time * 1.7f))), 1.55f, 1.2f + 1.5f * m.level);
                    else {
                        // A palm, four fingers of two bones, a thumb: open in the air, spread on the record.
                        const float mir = i == 1 ? 1.0f : -1.0f, curl = lerp(0.55f, 0.06f, sat((2.4f - q.y) / 2.0f)) + 0.12f * std::sin(time * 3 + float(i));
                        const V4 base = quatMul(yaw, quatAxis({0, 0, 1}, -q.tilt * 0.6f));
                        const float sc = 1.25f;
                        put(Mdl::HandPalm, at, base, sc);
                        for (int k = 0; k < 5; ++k) {
                            const bool thumb = k == 4;
                            const V3 kn = thumb ? V3{-0.35f, -0.10f, 1.25f * mir} : V3{1.28f, 0.10f, (-0.90f + 0.60f * float(k)) * mir};
                            const V4 a = quatMul(base, quatMul(quatAxis({0, 1, 0}, thumb ? -0.95f * mir : (0.16f - 0.11f * float(k)) * mir), quatAxis({0, 0, 1}, -curl * (0.8f + 0.1f * float(k)))));
                            const V3 p0 = at + quatRot(base, kn * sc);
                            put(Mdl::HandFinger, p0, a, sc);
                            const V3 p1 = p0 + quatRot(a, {1.12f * sc, 0, 0});
                            put(Mdl::HandFinger, p1, quatMul(a, quatAxis({0, 0, 1}, -curl * 1.25f)), sc * 0.86f);
                        }
                    }
                    break;
                case 1:
                    if (q.kind == 0) put(Mdl::Sub, ground(q.pos, q.y - 0.5f), quatYaw(angleOf(P0.pos - q.pos)), 1.7f, 1, 1 + 0.12f * m.kick);
                    else put(Mdl::Cone, ground(q.pos - ddir(q.ang) * (0.3f * q.k), q.y + 0.6f), quatMul(yaw, quatAxis({0, 0, 1}, 0.25f)), 1.05f + 0.16f * q.k, 1 + 2 * q.k);
                    break;
                case 2: {
                    const float under = sat((0.9f - q.y) * 1.5f);
                    const V4 r = quatMul(yaw, quatAxis({0, 0, 1}, i == 0 ? 0.25f * std::cos(float(std::fmod(m.beats, 16.0)) * kPi / 4) : 0.0f));
                    put(q.kind == 0 ? Mdl::WhaleHead : (q.kind == 2 ? Mdl::WhaleTail : Mdl::WhaleBody), ground(q.pos, q.y - under * 0.7f), r, q.kind == 0 ? 0.95f : (q.kind == 2 ? 0.9f : 1.15f - 0.05f * float(i)), q.open ? 1.6f : 0.5f);
                    if (under > 0.2f) thump(d, q.pos, 1.2f, -0.8f * d.rate);
                    break;
                }
                case 3:
                    if (q.kind == 0) {
                        const V3 hub{0, 13.5f, 0};
                        const V3 to = at - hub;
                        const V4 hang = quatMul(quatBetween({0, -1, 0}, to), quatYaw(q.k2 + kPi / 2));
                        put(Mdl::PendBob, at, hang, 1.1f, q.open ? 2.0f : 0.8f);
                        put(Mdl::PendArm, hub, hang, len(to) / 11.0f);
                        const V2 ax = ddir(q.k2);  // its road
                        d.beams.add({v4(ground(ax * -22.0f, 0.06f), 0.5f), v4(ground(ax * 22.0f, 0.06f), 0.5f), v4(rgb(P.danger) * 0.35f, 0.35f), {kCone, 2, 0, 0}});
                    }
                    break;
                case 4: {
                    const V4 roll = quatMul(quatYaw(q.ang), quatAxis({0, 0, 1}, -q.k));
                    shell = s.side ? V3{0.34f, 0.30f, 0.42f} : V3{0.92f, 0.93f, 0.98f};
                    mesh(Mdl::MirrorBall, at, roll, 1.05f, 2, shell, heart, 0.4f, white, 1, 1, 0);
                    for (int k = 0; k < 18; ++k) {  // its light on the floor and in the air
                        const float a = float(k) * 2.399f + B.ang * (k & 1 ? 1.0f : -0.7f), r2 = 4 + 17 * hashf(u32(k * 7 + 1));
                        const V2 sp = q.pos + ddir(a) * r2;
                        const V3 c = rgb(pal[0].acc[k % 3]);
                        d.light.add({{sp.x, sp.y, 0.75f, 0.45f}, {std::cos(a), std::sin(a), kPool, 0}, v4(c * 1.5f, 0)});
                        if (k < 9) d.beams.add({v4(at, 0.06f), v4(ground(sp, 0), 0.40f), v4(c * 0.10f, 0.05f), {kCone, 2, 0.6f, 0.2f}});
                    }
                    break;
                }
                case 5:
                    if (q.kind == 0) put(Mdl::SpeakerFace, at, yaw, 1.0f + 0.03f * m.kick, 1 + 2.5f * maxv(q.k, q.k2));
                    else put(Mdl::SpeakerLeg, ground(q.pos, q.y + q.k * 0.9f), yaw, 1.05f);
                    break;
                case 6:
                    if (q.kind == 0) put(Mdl::Machine, at, yaw, 1.15f, q.open ? 1.8f : 0.7f);
                    else put(Mdl::Reel, at, quatMul(quatYaw(kPi / 2), quatAxis({0, 0, 1}, q.ang)), 1.05f, 1.5f);
                    break;
                case 7: {
                    put(Mdl::HarpFrame, at, yaw, 1.45f, 1 + 2 * q.k);
                    const V2 sdv = perp(ddir(q.ang));
                    for (int k = 0; k < 9; ++k) {
                        const V2 b = q.pos + sdv * (1.52f * (-2.3f + 0.55f * float(k)));
                        const float sh = 0.06f * q.k * std::sin(time * 90 + float(k) * 2);
                        d.beams.add({v4(ground(b, 0.9f), sd ? 0.07f : 0.04f), v4(ground(b + ddir(q.ang) * sh, 9.4f - 0.18f * float(k)), sd ? 0.07f : 0.04f), v4(rgb(Q.acc[k % 3]) * (1.0f + 3 * q.k), 0.95f), {kLaser, float(sd), 0, 0}});
                    }
                    break;
                }
                case 8: put(Mdl::ChoirHead, at, quatMul(yaw, quatAxis({0, 0, 1}, -0.10f * q.k)), 1.15f, 0.8f + 3 * q.k, 1 + 0.10f * q.k); break;
                default:
                    if (q.kind == 0) {
                        shell = s.side ? V3{0.02f, 0.02f, 0.03f} : V3{0.05f, 0.05f, 0.06f};
                        heart = s.side ? V3{0.02f, 0.02f, 0.03f} : V3{0, 0, 0};
                        mesh(Mdl::Void, at, quatMul(quatYaw(q.ang), quatAxis({1, 0, 0}, time * 0.4f)), 1.0f + 0.05f * std::sin(time * 2), 2, shell, heart, 0, white * 0.7f, 1, 1, 0);
                        d.sprites.add({v4(at, 4.2f), v4(rgb(P.acc[1]) * 0.7f, 0.25f), {kRing, time, 0.06f, 2}});
                        d.pourPush({{q.pos.x, q.pos.y, 9, 9}, {1, 0, kPush, 0}, {-3.5f, 0, 0, 0}});
                    } else {
                        put(Mdl::Shard, at, quatMul(quatYaw(time * 2), quatAxis({0, 0, 1}, 0.4f)), 3.4f, 2);
                    }
                    break;
            }
        }
    }

    // ---- Bullets ----
    for (int i = 0; i < w.bullets; ++i) {
        const sim::Bullet& b = w.b[i];
        if (!b.on) continue;
        const bool here = b.side == 2 || b.side == s.side || s.split;
        const SidePal& P = pal[b.side == 2 ? s.side : b.side];
        const float sideF = cutAll && b.side < 2 ? float(b.side) : 2.0f, k = here || cutAll ? 1.0f : 0.16f;
        const V2 at = b.pos + b.vel * (lead * w.surge);
        const V3 c = rgb(P.danger) * (b.side == 1 ? 1.0f : 1.7f);
        const float grow = minv(b.t * 7, 1.0f) * (1 + 0.32f * pulse);  // they swell on the beat, as they leap
        if (b.kind == 1) {
            const V2 n = norm(b.vel) * 0.62f;
            d.beams.add({v4(ground(at - n, 0.6f), 0.21f), v4(ground(at + n, 0.6f), 0.21f), v4(c * k, k), {kLethal, sideF, 0, 0}});
        } else if (b.kind == 3) {
            d.sprites.add({v4(ground(at, 0.7f), 0.95f * grow), v4(c * k, k), {kDiamond, 0, 0, sideF}});
        } else if (b.kind == 4) {
            d.floor.add({v4(ground(at, 0.07f), 0.85f * grow), v4(c * k * 0.9f, k), {kFloorDisc, 0, 0, sideF}});
            d.sprites.add({v4(ground(at, 0.35f), 0.52f * grow), v4(c * k, k), {kBullet, 0, float(i) * 0.13f, sideF}});
        } else {
            d.sprites.add({v4(ground(at, 0.62f), b.r * 1.75f * grow), v4(c * k, k), {kBullet, 0, float(i) * 0.13f, sideF}});
        }
        if (here && (i & 1) == 0) light(at, 1.5f, rgb(P.danger) * (b.side ? 0.08f : 0.40f), 0.35f);
        if (b.t > 0.2f && (b.side == 2 || worldAt(at) == b.side)) RV_WHO('D', b.kind, ground(at, 0.62f), b.r * 1.2f);
    }

    // ---- Lines, discs and rings that hurt ----
    for (const sim::Beam& b : w.beam) {
        if (!b.on) continue;
        const bool here = b.side == 2 || b.side == s.side || s.split;
        const SidePal& P = pal[b.side == 2 ? s.side : b.side];
        const float sideF = b.side < 2 ? float(b.side) : 2.0f, k = here ? 1.0f : (cutAll ? 1.0f : 0.0f);
        if (k <= 0) continue;
        if (b.warn > 0) {
            const float u = 1 - b.warn / b.warn0;
            d.beams.add({v4(ground(b.a, 0.10f), 0.04f + b.w * 0.8f * u), v4(ground(b.b, 0.10f), 0.04f + b.w * 0.8f * u), v4(rgb(P.danger) * (0.25f + 0.35f * u), 0.45f), {kCone, sideF, 0, 0}});
            d.beams.add({v4(ground(b.a, 0.10f), 0.03f), v4(ground(b.b, 0.10f), 0.03f), v4(rgb(P.danger) * (0.7f + 0.6f * u), 0.9f), {kLaser, sideF, 0, 0}});
        } else {
            const float th = b.w * (1 + 0.12f * std::sin(time * 50));
            d.beams.add({v4(ground(b.a, 0.6f), th), v4(ground(b.b, 0.6f), th), v4(rgb(P.danger) * (b.side == 1 ? 1.0f : 2.4f), 1), {kLethal, sideF, 0, 0}});
            const V2 c = (b.a + b.b) * 0.5f, n = norm(b.b - b.a);
            d.light.add({{c.x, c.y, len(b.b - b.a) * 0.5f, 2.6f}, {n.x, n.y, kLine, 0}, v4(rgb(P.danger) * (b.side == 1 ? 0.2f : 1.1f), 0)});
            for (int q = 0; q < 4; ++q) {
                const V2 at = lerp(b.a, b.b, rng_.f());
                d.pourRipple({{at.x, at.y, 0.8f, 0.8f}, {1, 0, kBlob, 0}, {0, rng_.f(-2.5f, 2.5f), 0, 0}});
            }
        }
    }
    for (const sim::Blast& b : w.blast) {
        if (!b.on || !(b.side == 2 || b.side == s.side || cutAll)) continue;
        const SidePal& P = pal[b.side == 2 ? s.side : b.side];
        d.floor.add({v4(ground(b.pos, 0.09f), b.r), v4(rgb(P.danger) * (b.side == 1 ? 0.9f : 1.2f), 0.85f), {kWarn, 0, 1 - b.warn / b.warn0, float(b.side)}});
    }
    for (const sim::Ring& b : w.ring) {
        if (!b.on || !(b.side == 2 || b.side == s.side || cutAll)) continue;
        const SidePal& P = pal[b.side == 2 ? s.side : b.side];
        if (b.warn > 0) {  // it gathers for a beat: a ring closes on the place, a mark shows where the gap will be
            const float u = sat(b.warn);
            d.floor.add({v4(ground(b.pos, 0.10f), 1.4f + 4.6f * u), v4(rgb(P.danger) * (b.side == 1 || (b.side == 2 && s.side) ? 1.0f : 1.5f), 0.9f), {kFloorRing, 0, 0.05f + 0.05f * (1 - u), float(b.side)}});
            if (b.gapW > 0) d.floor.add({v4(ground(b.pos + ddir(b.gap) * (3.4f + 1.5f * (1 - u)), 0.10f), 1.0f), v4(rgb(P.acc[3]) * 1.0f, 0.8f), {kFloorRing, 0, 0.16f, float(b.side)}});
            continue;
        }
        // A wall of short pieces, so the gap shows.
        const int n = clampv(int(b.rad * 2.6f), 14, 64);
        for (int k = 0; k < n; ++k) {
            const float a0 = kTau * float(k) / float(n), a1 = kTau * (float(k) + 1.02f) / float(n), mid = (a0 + a1) * 0.5f;
            if (b.gapW > 0 && std::fabs(wrapPi(mid - b.gap)) < b.gapW) continue;
            const V2 p0 = b.pos + ddir(a0) * b.rad, p1 = b.pos + ddir(a1) * b.rad;
            if (len(p0) > 27) continue;
            d.beams.add({v4(ground(p0, 0.5f), b.w * 0.75f), v4(ground(p1, 0.5f), b.w * 0.75f), v4(rgb(P.danger) * (b.side == 1 || (b.side == 2 && s.side) ? 1.0f : 1.9f), 1), {kLethal, float(b.side), 0, 0}});
        }
        if (b.gapW > 0) {
            const V2 g = b.pos + ddir(b.gap) * b.rad;
            d.floor.add({v4(ground(g, 0.08f), maxv(b.rad * b.gapW * 0.8f, 0.6f)), v4(rgb(P.acc[3]) * 0.8f, 0.6f), {kFloorRing, 0, 0.14f, float(b.side)}});
        }
        d.pourRipple({{b.pos.x, b.pos.y, b.rad * 1.1f, b.rad * 1.1f}, {1, 0, kRingS, 0.9f}, {0, 0.8f, 0, 0}});
    }

    // ---- The strings they pluck: between the ship and the bolt, as many waves as the note is high ----
    for (Pluck& k : pluck_) {
        if (k.gone > 0.22f) continue;
        bool flies = false;
        for (int i = 0; i < w.shots && k.gone < 0.05f; ++i) {
            const sim::Shot& q = w.s[i];
            if (!q.on || q.kind != 0 || q.owner != k.owner || dot(q.vel, k.dir) < 35.8f) continue;
            const V2 o = q.pos - q.vel * (0.66f - q.life);
            if (len2(o - k.from) < 0.4f) flies = true, k.len = maxv(k.len, dot(q.pos - k.from, k.dir));
        }
        if (flies) k.gone = 0;
        const V2 a = w.p[k.owner].pos + w.p[k.owner].vel * lead, b = k.from + k.dir * k.len;
        const float left = 1 - k.gone / 0.22f;
        if (k.len > 1 && (k.side == 2 || s.side == 0 || cutAll))
            d.beams.add({v4(ground(a, 0.5f), 0.05f), v4(ground(b, 0.5f), 0.09f), v4(k.col * (0.85f * left), 0.6f * left), {kString, float(k.side), k.waves, k.swing * std::exp(-2.2f * k.t) * std::cos(k.t * 60)}});
    }

    // ---- Our shots: every one a note of the tune, the strong ones bigger. White light in the dark, ink on the bright side, and nothing else is: whatever
    // has a colour is not ours. ----
    int flying = 0;
    for (int i = 0; i < w.shots; ++i) flying += w.s[i].on && (w.s[i].kind == 0 || w.s[i].kind == 4);
    const float each = 1 / (1 + 0.05f * float(maxv(flying - 8, 0)));  // the more of them, the less light each
    for (int i = 0; i < w.shots; ++i) {
        const sim::Shot& q = w.s[i];
        if (!q.on) continue;
        const V2 at = q.pos + q.vel * lead, n = norm(q.vel);
        const bool boltish = q.kind == 0 || q.kind == 4;
        if (boltish) {
            const int on = q.side == 2 ? worldAt(at) : 0;
            const V3 c = on ? (q.hue ? kWheel[q.hue % 7] * 0.45f : ours(pal[1], 1)) : (q.hue ? lerp(kWheel[q.hue % 7], V3{1, 1, 1}, 0.30f) * 2.6f : ours(pal[0], 0) * (q.kind == 4 ? 0.9f : (q.accent ? 3.2f : 2.4f))) * ((0.25f + 0.75f * each) * (0.15f + 0.85f * smooth(1.4f, 4.2f, len(at - w.p[q.owner].pos))));  // (they light up as they leave: a salvo must not hide the ship)
            const float big = q.accent ? 1.9f : 1.25f;
            d.beams.add({v4(ground(at - n * (1.15f * (q.accent ? 1.5f : 1.1f) * (1 + 0.30f * float(w.p[q.owner].lv(sim::Cut::Sustain)))), 0.55f), 0.13f * big), v4(ground(at + n * 0.25f, 0.55f), 0.13f * big), v4(c, 1), {kBolt, q.side == 2 ? 2.0f : 0.0f, 0, 0}});
            if ((i & 3) == 0) light(at, 1.5f, rgb(pal[0].acc[3]) * 0.22f, 0);
            if (q.side == 2 || worldAt(at) == 0) RV_WHO('S', q.kind, ground(at - n * 0.45f, 0.55f), 0.13f * big);
        } else if (q.kind == 1) {  // a stroke of the brush, drying behind itself
            // One round sweep, thick in the middle. (Never an angle: some enemies are made of angles.)
            const V2 sd = perp(n);
            const int on = q.side == 2 ? worldAt(at) : 1;
            const V3 c = on ? (q.hue ? kWheel[q.hue % 7] * 0.45f : ours(pal[1], 1)) : (q.hue ? kWheel[q.hue % 7] * 1.6f : ours(pal[0], 0) * 1.6f);
            const float lf = sat(q.life / 0.2f);
            if (lf > 0.8f && (q.side == 2 || worldAt(at) == 1)) RV_WHO('S', q.kind, ground(at + n * 0.26f, 0.5f), 0.20f);
            const float R = 1.16f * q.r;
            auto sweep = [&](float a) { return at + sd * (R * std::sin(1.05f * a)) + n * (0.28f + R * (std::cos(1.05f * a) - 1)); };
            auto thick = [&](float a) { return 0.05f + 0.22f * (1 - minv(a * a, 1.0f)); };
            constexpr int kPieces = 5;
            for (int j = 0; j < kPieces; ++j) {
                const float a0 = -1 + 2.0f * float(j) / kPieces - 0.10f, a1 = -1 + 2.0f * float(j + 1) / kPieces + 0.10f;
                d.beams.add({v4(ground(sweep(a0), 0.5f), thick(a0)), v4(ground(sweep(a1), 0.5f), thick(a1)), v4(c, lf), {kBolt, q.side == 2 ? 2.0f : 1.0f, 0, 0}});
            }
            d.pourDye({{at.x, at.y, 0.7f, q.r * 1.25f}, {n.x, n.y, kBlob, 0}, v4(rgb(pal[1].acc[1]) * (0.13f * lf * (1 + 0.45f * float(w.p[q.owner].lv(sim::Cut::HeavyInk)))), 0)});
        } else if (q.kind == 2 && q.hue) {  // CONFETTI's
            const V3 c = kWheel[q.hue % 7];
            d.beams.add({v4(ground(at - n * 0.9f, 0.6f), 0.05f), v4(ground(at + n * 0.2f, 0.6f), 0.15f), v4(c * (s.side ? 0.9f : 2.8f), 1), {kBolt, 2, 0, 0}});
        } else if (q.kind == 2) {
            Inst I;
            I.pos = v4(ground(at, 0.7f), 0.85f), I.rot = quatYaw(angleOf(n)), I.colA = v4(worldAt(at) || q.side != 2 ? ours(pal[1], 1) : ours(pal[0], 0), 1), I.colB = v4(rgb(pal[1].acc[1]), 0), I.misc = {q.side == 2 ? 2.0f : 1.0f, 1, 1, 0};
            d.mesh.add({Mdl::Quill, u8(cutAll ? 1 : 0), I});
        } else if (q.kind == 3) {
            const float h = sat(q.life / (1.0f / (w.dBeat * float(sim::kTick))));
            d.sprites.add({v4(ground(q.pos, 0.5f + 13 * h * h), 0.8f), v4(rgb(pal[1].acc[1]), 1), {kGlow, 0, 0, q.side == 2 ? 2.0f : 1.0f}});
            d.floor.add({v4(ground(q.pos, 0.08f), q.r * (1 - 0.5f * h)), v4(rgb(pal[1].acc[1]), 0.4f), {kFloorRing, 0, 0.06f, q.side == 2 ? 2.0f : 1.0f}});
        } else {
            d.sprites.add({v4(ground(at, 0.6f), 0.45f), v4(rgb(pal[s.side].acc[3]) * 2.0f, 1), {kDiamond, time * 6, 0, 2}});
        }
    }

    // ---- The band on the label: a ring of dots for every instrument of the player's own, one turn of the needle long. The needle plays them. ----
    {
        int row = 0, rows = 0;
        const float now = float(fract(m.beats / 8)) * float(kRiffSteps);
        for (int k = 0; k < kRiffs; ++k)
            for (int i = 0; i < w.players; ++i)
                if (w.p[i].lv(sim::kRiffCut[k]) > 0) {
                    ++rows;
                    break;
                }
        const float apart = minv(0.41f, 3.75f / float(maxv(rows - 1, 1)));
        for (int k = 0; k < kRiffs; ++k) {
            int lv = 0;
            for (int i = 0; i < w.players; ++i) lv = maxv(lv, w.p[i].lv(sim::kRiffCut[k]));
            if (lv <= 0) continue;
            bool gold = false;
            for (int i = 0; i < w.players; ++i)
                for (int q = 0; q < sim::kMashes; ++q) gold = gold || (w.p[i].has(sim::Mash(q)) && (sim::kMash[q].a == sim::kRiffCut[k] || sim::kMash[q].b == sim::kRiffCut[k]));
            const float rad = 4.76f - apart * float(row++);
            const bool heard = kRiff[k].side == 2 || kRiff[k].side == s.side || w.dropping;
            const V3 c = gold ? cutColour(sim::kMashAt) : lerp(cutColour(int(sim::kRiffCut[k])), rgb(pal[s.side].acc[k % 3]), 0.35f);
            for (int n = 0; n < kRiffSteps; ++n) {
                const char sign = w.bandAt(k, lv, s.side, n);
                const V2 at = ddir(w.needleAt(s.side, double(n) / 4)) * rad;
                if (!sign) {  // a rest: only its place
                    d.floor.add({v4(ground(at, 0.06f), 0.065f), v4(c * (s.side ? 0.8f : 0.7f), 0.5f), {kFloorDisc, 0, 0, 2}});
                    continue;
                }
                float since = now - float(n);
                if (since < 0) since += float(kRiffSteps);
                const float hit = heard ? std::exp(-since * 0.45f) : 0.0f, r = (sign == 'o' ? 0.15f : (sign == 'X' ? 0.27f : 0.22f)) * (1 + 1.0f * hit) * (gold ? 1.25f : 1.0f) * (apart / 0.41f);
                const V3 col = s.side ? lerp(c * (heard ? 0.80f : 0.60f), rgb(pal[1].danger), 0.8f * hit) : c * ((heard ? 1.5f : 0.35f) + 3.4f * hit) + V3{1, 1, 1} * (1.1f * hit);
                d.floor.add({v4(ground(at, 0.07f), r), v4(col, heard ? 1.0f : 0.4f), {kFloorDisc, 0, 0, 2}});
            }
        }
    }

    // ---- What the fallen leave ----
    {
        int lamps = 0;
        for (int i = 0; i < sim::kMaxLoot; ++i) {
            const sim::Loot& q = w.loot[i];
            if (!q.on) continue;
            const float in = minv(q.t * 3, 1.0f), left = q.t > 19 ? 0.55f + 0.45f * std::sin(time * 13) : 1.0f;
            const V3 c = gift(s.side) * (s.side ? 1.0f : 1.35f);
            const V2 at = q.pos + q.vel * lead;
            const float size = (q.v >= 3 ? 0.62f : 0.46f) * (0.35f + 0.65f * easeOutBack(in, 2.0f)) * (1 + 0.20f * pulse);
            d.sprites.add({v4(ground(at, 0.62f + 0.16f * std::sin(time * 3 + float(i) * 1.7f) + 0.8f * (1 - in)), size), v4(c * left, left), {kQuaver, 0.20f * std::sin(time * 2.1f + float(i)), q.v >= 3 ? 1.0f : 0.0f, 2}});
            if ((i & 3) == 0 && lamps++ < 20) light(at, 1.6f, c * 0.10f, 0.3f);
            RV_WHO('N', 0, ground(at, 0.42f), 0.14f);
        }
    }

    // ---- Three cuts round a ship: rings to stay in; the outer one closes until the choice is made for you ----
    for (int i = 0; i < w.players; ++i) {
        const sim::Trio& T = w.trio[i];
        if (!T.open || !w.p[i].here || w.p[i].down) continue;
        const bool mine = i == who;
        const float age = float(w.beat - T.from), in = easeOutBack(sat(age * 1.5f), 1.6f), left = sat(float((T.to - w.beat) / maxv(T.to - T.from, 1.0))), ready = age > 1 ? 1.0f : 0.45f;
        for (int k = 0; k < 3; ++k) {
            const int c = w.offer[i][k];
            if (c < 0) continue;
            const float held = sat(T.hold[k] / sim::kOrbHold), r = sim::kOrbR * in * (1 + 0.05f * pulse), f2 = mine ? 1.0f : 0.35f;
            const V3 col = cutColour(c) * (s.side ? 0.95f : 1.5f);
            const V2 at = T.at[k];
            d.floor.add({v4(ground(at, 0.06f), r), v4(col * ((0.10f + 0.40f * held) * f2), (0.20f + 0.40f * held) * f2), {kFloorDisc, 0, 0, 2}});
            d.floor.add({v4(ground(at, 0.08f), r), v4(col * (1.3f * f2 * ready), f2), {kFloorRing, 0, 0.09f, 2}});
            if (mine) d.floor.add({v4(ground(at, 0.07f), r * (1 + 1.2f * left)), v4(col * 0.6f, 0.5f), {kFloorRing, 0, 0.025f, 2}});
            if (held > 0.01f) d.floor.add({v4(ground(at, 0.10f), r * 1.12f), v4(V3{1, 1, 1} * (s.side ? 0.1f : 2.6f), 1), {kArc, -kPi / 2, minv(held, 0.999f), 2}});
            d.beams.add({v4(ground(at, 0.1f), r * 0.80f), v4(ground(at, 5.5f), 0.5f), v4(col * ((0.09f + 0.30f * held) * f2), 0.14f * f2), {kCone, 2, 0.5f, 0.6f}});
            light(at, 4.2f, col * (0.28f * f2), 0.3f);
        }
    }

    // ---- Pickups, whirlpools ----
    for (const sim::Pickup& q : w.pick) {
        if (!q.on) continue;
        const SidePal& P = pal[s.side];
        const float blink = q.t > 26 ? 0.5f + 0.5f * std::sin(time * 14) : 1;
        if (q.kind >= sim::kSingleAt) {  // a single: a small record of light, spinning in a pillar of its own colour
            const V3 c = singleColour(q.kind - sim::kSingleAt, s.side);
            const float up = 1.25f + 0.22f * std::sin(time * 2.6f), k = blink * sat(q.t * 2);
            Inst I;
            I.pos = v4(ground(q.pos, up), 0.80f * easeOutBack(sat(q.t * 1.5f), 1.6f)), I.rot = quatMul(quatYaw(time * 2.2f), quatAxis({1, 0, 0}, 0.95f)), I.colA = v4(gift(s.side) * (s.side ? 1.25f : 0.95f), 1.0f), I.colB = v4(gift(s.side) * 1.3f, 0.10f * pulse), I.misc = {2, 1, -0.16f, 0};  // pressed flat: a golden record,
            d.mesh.add({Mdl::Hat, 0, I});
            I.pos.w *= 0.40f, I.colA = v4(c * (s.side ? 1.0f : 0.8f), 1.0f), I.colB = v4(c, 0), I.misc.z = -0.30f;  // with a label in the single's own colour
            d.mesh.add({Mdl::Hat, 0, I});
            d.beams.add({v4(ground(q.pos, 0.05f), 1.15f), v4(ground(q.pos, 15), 0.55f), v4(c * ((s.side ? 0.45f : 0.60f) * k), 0.40f * k), {kCone, 2, 0.4f, 0.8f}});
            d.sprites.add({v4(ground(q.pos, up), 2.3f + 0.4f * pulse), v4(c * ((s.side ? 0.6f : 0.75f) * k), 0.35f * k), {kGlow, 0, 0.4f, 2}});
            for (int j = 0; j < 2; ++j) d.floor.add({v4(ground(q.pos, 0.07f), 1.5f + 1.5f * float(fract(m.beats * 0.5 + 0.5 * j))), v4(c * ((s.side ? 1.0f : 1.8f) * k * (1 - 0.7f * float(fract(m.beats * 0.5 + 0.5 * j)))), 0.9f), {kFloorRing, 0, 0.07f, 2}});
            light(q.pos, 6.5f, c * (s.side ? 0.20f : 1.1f), 0.5f);
            continue;
        }
        Inst I;
        I.pos = v4(ground(q.pos, 0.95f + 0.18f * std::sin(time * 3)), 1.35f), I.rot = quatMul(quatYaw(time * 1.6f), quatAxis({0, 0, 1}, 0.4f)), I.colA = v4(gift(s.side) * (1.1f * blink), 1.0f),
        I.colB = v4(ours(P, 0), 0), I.misc = {2, 1, -1, 0};
        d.mesh.add({Mdl::Cell, 0, I});
        d.floor.add({v4(ground(q.pos, 0.07f), 1.6f + 0.25f * std::sin(time * 4)), v4(rgb(P.acc[3]) * 1.2f, 0.9f), {kFloorRing, 0, 0.09f, 2}});
        light(q.pos, 4, rgb(P.acc[3]) * 0.8f, 0.6f);
    }
    for (const sim::Whirl& q : w.whirl) {
        if (!q.on) continue;
        if (q.lv == 9) {  // BLACK HOLE: a disc of nothing in a ring of fire; it grows until it bursts
            const float u = sat(q.t / 4), r = 1.2f + 2.3f * easeOutCubic(sat(u * 1.4f)) + (u > 0.9f ? 2.0f * (u - 0.9f) * 10 : 0);
            const V3 c = rgb(pal[s.side].acc[1]), hot = lerp(c, V3{1, 1, 1}, 0.4f);
            const V3 none = s.side ? V3{0.02f, 0.02f, 0.03f} : V3{0, 0, 0};
            mesh(Mdl::Void, ground(q.pos, 1.0f), quatMul(quatYaw(time * 3), quatAxis({1, 0, 0}, time)), 0.30f * r, 2, none, none, 0, u > 0.85f ? 0.6f : 0.0f, 1, 1, 0);
            for (int j = 0; j < 3; ++j) d.floor.add({v4(ground(q.pos, 0.08f + 0.02f * float(j)), r * (1.5f + 0.55f * float(j)) * (1 - 0.25f * float(fract(q.t * 2 + 0.33f * float(j))))), v4(lerp(hot, c, 0.4f * float(j)) * (s.side ? 1.0f : 2.4f), 0.95f), {kFloorRing, time * 5, 0.07f, 2}});
            d.sprites.add({v4(ground(q.pos, 1.0f), r * 1.9f), v4(hot * (s.side ? 0.8f : 1.5f), 0.4f), {kRing, time, 0.10f, 2}});
            d.pourPush({{q.pos.x, q.pos.y, 17, 17}, {1, 0, kPush, 0}, {-22.0f, 0, 0, 0}}), d.pourPush({{q.pos.x, q.pos.y, 15, 15}, {1, 0, kSwirl, 0}, {26.0f, 0, 0, 0}});
            d.pourRipple({{q.pos.x, q.pos.y, 3.4f, 3.4f}, {1, 0, kBlob, 0}, {0, -9.0f * u, 0, 0}});
            light(q.pos, 9, c * (s.side ? 0.15f : 0.9f), 0.9f);
            continue;
        }
        d.pourPush({{q.pos.x, q.pos.y, 6, 6}, {1, 0, kSwirl, 0}, {9.0f, 0, 0, 0}});
        d.pourPush({{q.pos.x, q.pos.y, 7, 7}, {1, 0, kPush, 0}, {-5.0f, 0, 0, 0}});
        ink(d, q.pos, 1.6f, rgb(pal[q.side].acc[2]), 0.16f * d.rate);
        d.floor.add({v4(ground(q.pos, 0.07f), 5.5f * (1 - 0.35f * float(fract(q.t)))), v4(rgb(pal[q.side].acc[2]), 0.6f), {kFloorRing, time * 5, 0.05f, float(q.side)}});
    }

    // ---- The ships ----
    // One, put together: the hull, its heart, two blades and two claws that turn where they hang (forge/sculpt.cpp), fire behind the engines.
    struct Pose {
        float open, pinch, back, thrust;  // radians the blades stand out, the claws close; how far the claws are thrown back; 0..1
    };
    auto putShip = [&](V3 at3, V4 rot, float size, int sd, V3 shell, V3 heart, float glow, float white, float ghost, const Pose& k, V3 fire) {
        auto part = [&](Mdl md, V3 hinge, V4 turn, float sc = 1) { mesh(md, at3 + quatRot(rot, hinge * size), quatMul(rot, turn), size * sc, sd, shell, heart, glow, white, 1, 1, ghost); };
        part(Mdl::Ship, {0, 0, 0}, quatYaw(0));
        part(Mdl::ShipCore, {0.15f, 0.25f, 0}, quatAxis({1, 0, 0}, time * 1.7f), 1 + 0.18f * pulse);
        for (float z : {1.0f, -1.0f}) {
            part(z > 0 ? Mdl::ShipBladeR : Mdl::ShipBladeL, {-0.45f, 0.05f, 0.46f * z}, quatMul(quatYaw(-k.open * z), quatAxis({1, 0, 0}, -0.7f * k.open * z)));
            part(z > 0 ? Mdl::ShipClawR : Mdl::ShipClawL, {-k.back, -0.10f, 0.52f * z}, quatYaw(-k.pinch * z));
        }
        const V3 behind = quatRot(rot, {-1, 0, 0});
        for (int j = -1; j <= 1; ++j) {
            const float r = (j ? 0.150f : 0.105f) * size, l = (j ? 0.55f : 0.40f) * (0.55f + 1.15f * k.thrust + 0.30f * pulse) * size * (0.94f + 0.06f * std::sin(time * 57 + float(j)));
            const V3 from = at3 + quatRot(rot, V3{j ? -0.93f : -0.96f, j ? 0.02f : 0.08f, 0.30f * float(j)} * size);
            d.beams.add({v4(from, r), v4(from + behind * l, 0.03f * size), v4(fire, 0.85f), {kCone, 2, 0, 1}});
            d.beams.add({v4(from, r * 0.42f), v4(from + behind * (l * 0.55f), 0.02f * size), v4(lerp(fire, V3{1, 1, 1} * maxv(fire.x, maxv(fire.y, fire.z)), 0.6f), 1), {kCone, 2, 0, 1}});
        }
    };
    for (int i = 0; i < w.players; ++i) {
        const sim::Player& q = w.p[i];
        if (q.here && q.down && w.players > 1) {  // fallen: a pillar of light where they lie, a ring that fills while somebody stands by
            const SidePal& P = pal[s.side];
            const V3 c = rgb(P.danger) * (0.8f + 0.4f * std::sin(time * 6));
            d.floor.add({v4(ground(q.pos, 0.07f), 3.4f), v4(c, 0.8f), {kFloorRing, 0, 0.05f, 2}});
            if (q.revive > 0) d.floor.add({v4(ground(q.pos, 0.09f), 2.9f), v4(rgb(P.acc[3]) * (s.side ? 1.0f : 2.0f), 1), {kArc, -kPi / 2, minv(q.revive / 4, 0.999f), 2}});
            d.beams.add({v4(ground(q.pos, 0.1f), 0.7f), v4(ground(q.pos, 11), 0.2f), v4(c * 0.5f, 0.35f), {kCone, 2, 0.4f, 0.8f}});
            light(q.pos, 5, c * 0.7f, 0.5f);
            continue;
        }
        if (!q.here || q.down) continue;
        const bool mine = i == who;
        const int sd = mine || q.side == s.side || s.split ? 2 : q.side;
        const int on = s.split ? s.side ^ int(dot(q.pos, s.normal) > s.offset) : (mine ? s.side : q.side);  // the world under it
        const SidePal& P = pal[on];
        const V2 at = q.pos + q.vel * lead;
        const V3 own = rgb(P.acc[djAccent(P, on, i)]);
        const float bank = clampv(cross(ddir(q.ang), q.vel) * 0.045f, -0.55f, 0.55f), speed = len(q.vel);
        const float y = 0.72f + 0.07f * std::sin(time * 3.1f) + 0.05f * m.kick;
        const V4 rot = quatMul(quatYaw(q.ang), quatMul(quatAxis({1, 0, 0}, bank), quatAxis({0, 0, 1}, -0.012f * speed * dot(ddir(q.ang), norm(q.vel)))));
        const bool blink = q.safe > 0 && !w.dropping && !w.building && w.phase != sim::Phase::RunOut && q.safe > 0.12f && q.hits > 0 && q.fresh <= 0 && std::sin(time * 32) > 0.2f;  // (in a ring it is safe without blinking)
        const V3 shell = on ? V3{0.035f, 0.05f, 0.14f} : V3{0.66f, 0.70f, 0.86f}, heart = own * (on ? 1.0f : 1.1f);
        const float giant = q.on(sim::Single::Giant) ? sat(minv(sim::kSingle[int(sim::Single::Giant)].beats - q.single[int(sim::Single::Giant)], q.single[int(sim::Single::Giant)]) * 1.5f) : 0.0f, big = 1 + 1.5f * giant * (1 + 0.06f * pulse) + 0.05f * strike_[i];
        const float glow = 0.60f + 0.25f * m.kick + 0.55f * strike_[i] + (q.charge > 0 || q.on(sim::Single::DoubleTime) ? 0.5f : 0.0f) - 0.10f * giant, white = w.building ? 0.25f + 0.25f * std::sin(time * 40) : 0.0f;
        // It moves with the music: every note throws the claws back and the blades out, speed folds them, a drop spreads them.
        const float fast = sat(speed / 13);
        const Pose pose{0.06f + 0.17f * strike_[i] - 0.20f * fast + (w.dropping ? 0.16f + 0.05f * std::sin(float(m.beats) * kTau) : 0.0f) + 0.03f * std::sin(time * 2.3f) + (w.building ? 0.05f * std::sin(time * 47) : 0.0f),
                        0.05f + 0.10f * strike_[i], 0.07f * strike_[i], clampv(dot(q.vel, ddir(q.ang)) / 12, -0.25f, 1.0f) + (w.dropping ? 0.4f : 0.0f)};
        if (!blink) putShip(ground(at, y * big + 0.06f), rot, 1.16f * big, sd, shell, heart, glow, white, 0.5f, pose, own * (on ? 0.95f : 1.7f));
        // Its cells are a halo on the floor (the first game's), an arc each, open in front. On every beat light runs round it from the back.
        {
            const int n = clampv(q.cellsMax, 5, 8);
            const float open = 1.30f, step = (kTau - open - 0.16f) / float(n), half = step * 0.5f - 0.045f, beat = float(fract(m.beats));
            for (int k = 0; k < n; ++k) {
                // Counted from the back: the first to go are the ones in front, the last is the one behind.
                const float off = (n & 1) ? float((k + 1) / 2) * ((k & 1) ? 1.0f : -1.0f) : (float(k / 2) + 0.5f) * ((k & 1) ? -1.0f : 1.0f);
                const float run = beat - 0.10f * std::fabs(off), lit = 0.55f + 0.65f * (run >= 0 ? std::exp(-run * 5) : 0.0f);
                const bool have = k < q.cells, last = q.cells <= 1;
                const V3 c = !have ? own * (on ? 0.6f : 0.16f) : (last ? rgb(P.danger) * (1.0f + 0.6f * std::sin(time * 12)) : own * (on ? 0.9f : 1.25f * lit));
                d.floor.add({v4(ground(at, 0.07f), 2.20f * big), v4(c, have ? (on ? 0.45f + 0.55f * lit : 1.0f) : 0.18f), {kArc, q.ang + kPi + off * step - half, 2 * half / kTau, mine ? 2.0f : float(sd)}});
            }
        }
        light(at, 6.5f * big, own * (on ? 0.10f : 0.55f), 1.3f);
        RV_WHO('P', i, ground(at, y), 1.4f * big);
        // What the singles do round it: each has its ring, which runs down as it plays out.
        int nth = 0;
        for (int k = 0; k < sim::kSingles; ++k) {
            if (q.single[k] <= 0) continue;
            const V3 c = singleColour(k, on);
            const float left = q.single[k] / sim::kSingle[k].beats, end = q.single[k] < 4 ? 0.55f + 0.45f * std::sin(time * 20) : 1;
            d.floor.add({v4(ground(at, 0.08f), (2.75f + 0.42f * float(nth++)) * (0.6f + 0.4f * big)), v4(c * ((on ? 1.0f : 2.0f) * end), 1), {kArc, -kPi / 2, minv(left, 0.999f), 2}});
        }
        if (q.on(sim::Single::Chorus))
            for (float o : {-1.0f, 1.0f}) {
                const V2 g = at + perp(q.aimAt) * (2.5f * o) - q.aimAt * (1.3f + 0.15f * std::sin(time * 4 + o));
                const V3 c = singleColour(int(sim::Single::Chorus), on);
                putShip(ground(g, y), quatYaw(q.ang), 0.86f, sd, lerp(shell, c, 0.5f), c, glow * 1.3f, 0.12f * pulse, 0.3f, pose, c * (on ? 0.9f : 1.3f));
                d.sprites.add({v4(ground(g, y), 1.1f), v4(c * (on ? 0.5f : 0.6f), 0.25f), {kGlow, 0, 0.3f, 2}});
            }
        if (q.on(sim::Single::Magnet)) {
            const float u = float(fract(m.beats));
            d.floor.add({v4(ground(at, 0.07f), 11 * (1 - u) + 1), v4(singleColour(int(sim::Single::Magnet), on) * ((on ? 0.8f : 1.2f) * u), 0.7f), {kFloorRing, 0, 0.03f, 2}});
        }
        if (q.on(sim::Single::DoubleTime)) sparks(d, ground(at, 0.6f), 6, 6, singleColour(int(sim::Single::DoubleTime), on), {1, 1, 1}, 2, kSpark, 0.045f, 0.4f, 1, ground(ddir(q.ang) * -1.0f, 0.2f));
        if (giant > 0) d.sprites.add({v4(ground(at, 1.2f), 4.6f * big * 0.6f), v4(singleColour(int(sim::Single::Giant), on) * (0.45f * giant), 0.25f), {kGlow, 0, 0.3f, 2}});
        const V2 back = at - ddir(q.ang) * 1.05f;
        // Its wake: the liquid carries it off.
        d.pourDye({{back.x, back.y, 0.62f, 0.62f}, {1, 0, kBlob, 0}, v4(own * ((on ? 0.40f : 0.55f) * (0.055f + 0.012f * speed)), 0)});
        d.pourPush({{at.x, at.y, 1.9f, 1.9f}, {1, 0, kBlob, 0}, {q.vel.x * 0.24f, q.vel.y * 0.24f, 0, 0}});
        d.pourRipple({{at.x, at.y, 1.0f, 1.0f}, {1, 0, kBlob, 0}, {0, -0.05f * speed, 0, 0}});
        if (const int sl = q.lv(sim::Cut::Slipmat); sl && speed > 5.5f) {  // it cuts behind itself
            const V2 b = at - norm(q.vel) * 1.4f, sdv = perp(norm(q.vel));
            for (float o : {-1.0f, 1.0f})
                d.beams.add({v4(ground(b + sdv * (o * 0.35f), 0.35f), 0.10f), v4(ground(b + sdv * (o * (0.8f + 0.15f * float(sl))) - norm(q.vel) * (1.4f + 0.5f * float(sl)), 0.25f), 0.02f), v4(rgb(P.acc[1]) * (on ? 0.9f : 1.8f), 0.9f), {kBolt, 2, 0, 0}});
        }
        if (q.fresh > 0) d.floor.add({v4(ground(at, 0.07f), 2.5f + 0.2f * std::sin(time * 20)), v4(rgb(P.acc[1]) * (0.5f * sat(q.fresh)), 0.6f), {kFloorRing, 0, 0.05f, 2}});
        if (w.building || w.dropping) {
            d.sprites.add({v4(ground(at, 0.7f), w.dropping ? 2.6f + 0.5f * m.kick : 1.4f + 2.0f * float(sat(1 - (w.dropFrom - w.beat) / 6))), v4(own * 0.28f, 0.10f), {kGlow, 0, 0.2f, 2}});
            if (w.dropping) sparks(d, ground(at, 0.5f), 14, 9, rgb(pal[0].acc[rng_.i(3)]), {1, 1, 1}, 2, kEmber, 0.06f, 0.8f);
        }
        if (const int hh = q.lv(sim::Cut::HiHats)) {
            const int c = hh == 1 ? 2 : (hh == 2 ? 3 : 5);
            const float cut = riffAt(RiffHats, hh, i64(std::floor(m.beats * 4))) ? std::exp(-float(fract(m.beats * 4)) * 3.0f) : 0.0f;  // on the note they cut
            for (int k = 0; k < (q.has(sim::Mash::Planetarium) ? c + 6 : c); ++k) {
                const V2 p2 = k < c ? at + ddir(q.hatAng + kTau * float(k) / float(c)) * q.hats() : at + ddir(-0.6f * q.hatAng + kTau * float(k - c) / 6) * 5.2f;
                mesh(Mdl::Hat, ground(p2, 0.7f), quatMul(quatYaw(time * 14), quatAxis({1, 0, 0}, 0.2f)), 0.85f + 0.22f * cut, sd, on ? ours(P, 1) : ours(P, 0) * 0.9f, own, 1.0f + 2.6f * cut, 0.25f * cut, 1, 1, 0);
            }
        }
        if (q.aimed && mine) {  // where the thumb points
            const V2 a = at + q.aimAt * 2.6f, b2 = at + q.aimAt * 8.5f;
            d.beams.add({v4(ground(a, 0.12f), 0.03f), v4(ground(b2, 0.12f), 0.02f), v4((on ? rgb(P.acc[3]) : own) * 0.7f, 0.5f), {kLaser, 2, 0, 1}});
        }
    }

    // ---- What is still fading ----
    for (const Fx& q : fx_) {
        if (q.t >= q.dur) continue;
        const float u = q.t / q.dur, k = 1 - u;
        if (q.kind == 0) d.floor.add({v4(q.pos, q.size * (0.25f + 0.75f * easeOutCubic(u))), v4(q.col * k, k), {kFloorRing, 0, q.k * (0.4f + k), float(q.side)}});
        else if (q.kind == 1) {
            if (q.side == 3) d.sprites.add({v4(q.pos + V3{0, 1.5f * u, 0}, q.size * (0.45f + 0.75f * easeOutCubic(u))), v4(q.col * (k * 0.8f), k * 0.80f), {kGlow, 0, 0, 2}});
            else d.sprites.add({v4(q.pos, q.size * (0.7f + 0.5f * u)), v4(q.col * (k * k), k * 0.7f), {kGlow, 0, 0.8f, float(q.side)}});
            if (q.size > 1.2f && q.side != 3) light({q.pos.x, q.pos.z}, q.size * 3, q.col * (0.5f * k), 0);
        } else if (q.kind == 4) {
            d.beams.add({v4(q.pos, q.size * k), v4(q.to, q.size * k), v4(q.col * (3.0f * k), k), {kLaser, float(q.side), 0, 0}});
            d.beams.add({v4(q.pos, q.size * 0.35f * k), v4(q.to, q.size * 0.35f * k), v4({3 * k, 3 * k, 3 * k}, k), {kLaser, float(q.side), 0, 0}});
        } else if (q.kind == 3) {
            V3 p = q.pos;
            const V3 dv = q.to - q.pos;
            const V3 sdv = norm(cross(dv, {0, 1, 0}));
            for (int i = 1; i <= 4; ++i) {
                const V3 n = i == 4 ? q.to : q.pos + dv * (float(i) / 4) + sdv * (0.5f * (hashf(u32(i * 31 + int(time * 40))) - 0.5f) * 2);
                d.beams.add({v4(p, q.size), v4(n, q.size), v4(q.col * (3.2f * k), k), {kLaser, float(q.side), 0, 0}});
                p = n;
            }
        }
    }

    // The side that is about to end: a line of light closes in from the rim.
    if (w.dir.floodAt >= 0) {
        const float left = float(w.dir.floodAt - w.beat);
        if (left < 8 && left > 0) {
            const float r = 26 * sat(left / 8 + 0.02f), sf = float(w.dir.floodSide);
            const SidePal& P = pal[w.dir.floodSide];
            for (int k = 0; k < 3; ++k) d.floor.add({v4({0, 0.09f, 0}, r + 0.5f * float(k)), v4(rgb(P.danger) * (1.2f - 0.3f * float(k)), 0.8f), {kFloorRing, 0, 0.018f, sf}});
            d.light.add({{0, 0, r * 1.05f, r * 1.05f}, {1, 0, kRingS, 0.95f}, v4(rgb(P.danger) * (sf > 0.5f ? 0.15f : 0.5f), 0)});
        }
    }
}

}  // namespace rv
