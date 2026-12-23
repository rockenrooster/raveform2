#include "game/stage.h"

#include <cstring>

namespace rv {

namespace {
constexpr float kLampR = 39, kLampH = 19;
V2 polar(float r, float a) { return {r * std::cos(a), r * std::sin(a)}; }
}  // namespace

void Stage::start(int record) {
    rec_ = record;
    turn_ = 0;
    std::memset(static_cast<void*>(laser_), 0, sizeof laser_);
}

void Stage::update(float dt, const MusicState& m, float hype, float drop, float build) {
    turn_ += dt * 0.035f;  // the backdrop: once round in three minutes
    hype_ = damp(hype_, hype, 2.5f, dt), drop_ = damp(drop_, drop, 5.0f, dt), build_ = build;
    energy_ = damp(energy_, sat(m.level * 0.7f + hype * 0.35f + drop * 0.6f) * (1 - 0.75f * calm), 3.0f, dt);
    for (Laser& l : laser_) l.on = damp(l.on, 0, 4.5f, dt);
    for (float& h : head_) h = damp(h, 0.30f, 3.2f, dt);
    // Every note of the lead is a laser, every chord turns lamps on.
    for (int i = 0; i < m.cueCount; ++i) {
        const LightCue& c = m.cues[i];
        if (c.voice == 0 || c.voice == 3) {
            Laser& l = laser_[nextLaser_++ & 31];
            l.on = c.voice == 0 ? 1.0f : 0.55f;
            l.hue = float(c.pitch % 12) / 12;
            l.aim = (float(c.pitch) - 66) / 24;
            l.from = (nextLaser_ >> 0) & 3;
        } else if (c.voice == 1) {
            head_[c.pitch & 7] = 1.2f;
        }
    }
    const int b = int(std::floor(m.beats));
    if (b != beat_) {
        beat_ = b;
        head_[(b * 3) & 7] = 1.3f, head_[(b * 3 + 4) & 7] = 1.3f;
    }
}

void Stage::draw(FrameU& f, DrawList& d, const MusicState& m, const View& v, const SideState& s, float needle, float needleDir, float time) {
    const RecordLook& L = recordLook(rec_);
    std::memcpy(static_cast<void*>(f.side), L.side, sizeof f.side);
    for (SidePal& p : f.side) {  // the sky bodies ride the backdrop's turn, at a quarter of its pace so they stay in sight
        const V2 h = rot({p.sunDir.x, p.sunDir.z}, -std::sin(turn_ * 0.7f) * 0.45f);
        p.sunDir.x = h.x, p.sunDir.z = h.y;
    }
    const float beat = float(fract(m.beats)), bar = float(fract(m.beats / 4));
    f.eye = v4(v.eye, float(std::fmod(double(time), 900.0)));
    f.focus = v4({v.at.x, 0, v.at.z}, v.bend);
    f.beat = {beat, bar, float(std::fmod(m.beats, 4096.0)), m.beatSeconds()};
    f.pulse = {m.kick, m.snare, m.hat, m.bass};
    f.pulse2 = {m.lead, m.chord, m.level, hype_};
    f.disc = {kDiscR, kLabelR, turn_, 1.0f / kDomain};
    f.label = {float(L.label), 0, 0, 0};
    for (int i = 0; i < 64; ++i) (&f.spec[i / 4].x)[i % 4] = m.spec[i];
    for (int i = 0; i < 256; ++i) (&f.wave[i / 4].x)[i % 4] = m.wave[i];
    f.flip = {s.centre.x, s.centre.y, s.wave ? s.radius : -10.0f, s.soft};
    const float now = float(s.side), was = s.wave ? 1 - now : now;
    f.sides = {now, was, s.split ? 1.0f : 0.0f, s.wave ? s.glow : 0.0f};
    f.split = {s.normal.x, s.normal.y, s.offset, s.height};
    f.needle = {needle, needleDir, needleGlow, 2.6f};

    // Lamps: heads on a ring above the crowd, their pools sweeping the record in patterns that change every eight bars.
    const int prog = int(m.beats / 32) % 4;
    const float t = float(m.beats) * 0.25f;
    for (int i = 0; i < 8; ++i) {
        const float a = kTau * float(i) / 8 - turn_ + 0.2f;
        const V2 b = polar(kLampR, a);
        const V3 from{b.x, kLampH + 2.5f * std::sin(float(i) * 1.7f), b.y};
        V2 aim;
        const float ph = float(i) * kTau / 8;
        switch (prog) {
            case 0: aim = polar(13 + 7 * std::sin(t * 1.1f + ph * 2), a + kPi + 0.9f * std::sin(t * 0.8f)); break;
            case 1: aim = polar(9 + 8 * std::sin(t * 1.6f), a + t * 0.9f + ((i & 1) ? 0.7f : -0.7f)); break;
            case 2: aim = V2{std::sin(t * 1.3f + ph) * 17, std::cos(t * 0.9f + ph * 3) * 13}; break;
            default: aim = polar(18, t * ((i & 1) ? 1.0f : -1.0f) + ph); break;
        }
        aim = lerp(aim, V2{v.at.x, v.at.z}, build_ * 0.85f);  // a build: they all find the ship
        const float on = head_[i] * (0.35f + 0.9f * energy_) * (1 - 0.55f * build_);
        const V3 col[3] = {{f.side[s.side].acc[0].x, f.side[s.side].acc[0].y, f.side[s.side].acc[0].z},
                           {f.side[s.side].acc[1].x, f.side[s.side].acc[1].y, f.side[s.side].acc[1].z},
                           {f.side[s.side].acc[2].x, f.side[s.side].acc[2].y, f.side[s.side].acc[2].z}};
        V3 c = col[i % 3];
        if (s.side == 1) c = lerp(c, {1, 0.97f, 0.92f}, 0.55f);
        f.lamp[2 * i] = v4(from, 1.0f / 34);
        f.lamp[2 * i + 1] = v4(c * (on * 3.4f), 1);
        d.beams.add({v4(from, 0.25f), v4(ground(aim, 0.0f), 3.1f), v4(c * (0.085f * on), 0.10f * on), {kCone, 2, 0.85f, 0.35f}});
        const V2 dir = norm(aim - b);
        const float inc = len(aim - b) / from.y;
        d.light.add({{aim.x, aim.y, 3.3f * std::sqrt(1 + inc * inc * 0.5f), 3.3f}, {dir.x, dir.y, kPool, 0}, v4(c * (0.55f * on), 0)});
    }

    // Lasers: fans from four gates behind the crowd, over the record.
    for (int i = 0; i < 32; ++i) {
        const Laser& l = laser_[i];
        const float on = l.on * (0.25f + 0.75f * energy_) * (1 - 0.6f * calm);
        if (on < 0.03f) continue;
        const float a = -kPi * 0.5f + (float(l.from) - 1.5f) * 0.62f - std::sin(turn_) * 0.3f;
        const V2 g = polar(44, a);
        const V3 from{g.x, 7.5f, g.y};
        const float fan = a + kPi + l.aim * 0.8f + 0.22f * std::sin(float(m.beats) * 0.5f + float(i));
        const V2 to = g + polar(95, fan);
        const V3 end{to.x, 9.5f + 9.0f * std::sin(l.aim * 3 + float(i)), to.y};
        const V3 c = l.hue < 0.5f ? V3{f.side[0].acc[1].x, f.side[0].acc[1].y, f.side[0].acc[1].z} : V3{f.side[0].acc[2].x, f.side[0].acc[2].y, f.side[0].acc[2].z};
        d.beams.add({v4(from, 0.05f), v4(end, 0.09f), v4(c * (2.6f * on), 0.35f * on), {kLaser, 2, 0.8f, 0.45f}});
        d.sprites.add({v4(from, 1.6f), v4(c * (1.6f * on), 0.3f * on), {kFlare, 0, 0, 2}});
    }

    // Props.
    for (int k = 0; k < 2; ++k) {
        const SidePal& P = f.side[k];
        const int n = L.props[k];
        for (int i = 0; i < n; ++i) {
            const float h = hashf(u32(i * 31 + k * 977 + rec_ * 13));
            const float a = kTau * (float(i) + 0.35f * h) / float(n) - turn_;
            const float r = L.propR[k] + 9 * hashf(u32(i * 7 + k * 5 + 3));
            const float sc = L.propScale[k] * (0.85f + 0.5f * hashf(u32(i * 17 + 1)));
            Inst I;
            const V2 p = polar(r, a);
            I.pos = {p.x, d.crowdY - 0.5f, p.y, sc};
            I.rot = quatYaw(a + kPi + (h - 0.5f) * 0.5f);
            const V3 accent = (i & 1) ? V3{P.acc[0].x, P.acc[0].y, P.acc[0].z} : V3{P.acc[1].x, P.acc[1].y, P.acc[1].z};
            const V3 shell = k ? V3{P.vinyl.x, P.vinyl.y, P.vinyl.z} : V3{0.16f, 0.16f, 0.20f};
            const float lit = k ? 0.6f : 0.25f + 1.0f * m.spec[(i * 5) % 40] + 0.6f * m.kick;
            I.colA = v4(shell, lit);
            I.colB = v4(accent, 0);
            I.misc = {float(k), 1, 1, 0};
            const bool cut = s.wave || s.split;
            if (!cut && k != s.side) continue;
            d.mesh.add({L.prop[k], u8(cut ? 1 : 0), I});
        }
    }
    // The spindle.
    {
        const SidePal& P = f.side[s.side];
        Inst I;
        I.pos = {0, 0, 0, 0.8f};
        I.rot = quatYaw(needle);
        I.colA = {P.body[0].x, P.body[0].y, P.body[0].z, 0.8f + m.kick};
        I.colB = {P.acc[1].x, P.acc[1].y, P.acc[1].z, 0};
        I.misc = {2, 1, 1, 0};
        d.mesh.add({Mdl::Spindle, 0, I});
        d.light.add({{0, 0, 5, 5}, {1, 0, kLight, 0}, v4(V3{P.acc[1].x, P.acc[1].y, P.acc[1].z} * (0.5f + m.kick), 0.6f)});
    }
    for (int k = 0; k < 2; ++k)
        if (s.wave || s.split || k == s.side) arm(f, d, m, v, s, k, k == s.side ? needle : needleOther, k == s.side ? needleDir : -needleDir, time);
    // The needle's blade of light, standing on the record.
    if (needleGlow > 0.01f) {
        const V2 e = polar(kDiscR, needle);
        const SidePal& P = f.side[s.side];
        const V3 c = s.side ? V3{P.acc[2].x, P.acc[2].y, P.acc[2].z} : V3{P.acc[1].x, P.acc[1].y, P.acc[1].z};
        const float k = needleGlow;
        const float sf = s.wave || s.split ? float(s.side) : 2.0f;
        d.beams.add({{0, 0.8f, 0, 0.55f}, {e.x, 0.6f, e.y, 0.65f}, v4(c * (0.20f * k), 0.24f * k), {kCone, sf, 0.4f, 0}});
        d.beams.add({{0, 0.16f, 0, 0.045f}, {e.x, 0.16f, e.y, 0.06f}, v4(lerp(c, {1, 1, 1}, 0.35f) * (3.2f * k), 0.9f * k), {kLaser, sf, 0.3f, 0}});
        d.light.add({{e.x * 0.5f, e.y * 0.5f, kDiscR * 0.5f, 3.0f}, {std::cos(needle), std::sin(needle), kLine, 0}, v4(c * (0.9f * k), 0)});
        for (int i = 0; i < 3; ++i) {  // it stirs the liquid as it passes, and leaves a little of its own
            const float r = 7.5f + 7.5f * float(i);
            const V2 p = polar(r, needle), td = V2{-std::sin(needle), std::cos(needle)} * needleDir;
            d.pourPush({{p.x, p.y, 3.2f, 1.6f}, {std::cos(needle), std::sin(needle), kBlob, 0}, {td.x * 1.1f * k, td.y * 1.1f * k, 0, 0}});
            d.pourDye({{p.x, p.y, 4.0f, 0.5f}, {std::cos(needle), std::sin(needle), kBlob, 0}, v4(c * (0.022f * k), 0)});
        }
    }
}

// The needle itself: a cartridge as big as a house on the rim, its arm swung in over the crowd.
void Stage::arm(FrameU& f, DrawList& d, const MusicState& m, const View& v, const SideState& s, int side, float a, float dir, float time) {
    const SidePal& P = f.side[side];
    const V2 rim = polar(kDiscR - 0.75f, a), out = polar(1, a);
    constexpr float kBig = 1.75f;
    const V3 hub = V3{-27.6f, 5.75f, 0.4f} * kBig;  // its bearing, in the model's own space
    const float up = 0.20f * smooth(0, 1, armUp) + 0.004f * std::sin(time * 23) * (1 - armUp) * (0.4f + m.bass);
    const V4 yaw = quatYaw(a + kPi), tilt = quatAxis({0, 0, 1}, up);
    const V3 at = ground(rim, 0) + quatRot(yaw, hub + quatRot(tilt, hub * -1.0f));
    // Near the lens it dissolves rather than fill the picture.
    float near = 1e9f;
    for (int i = 0; i <= 8; ++i) {
        const float r = (1 + 30 * float(i) / 8) * kBig;
        near = minv(near, len(v.eye - (ground(rim + out * r, 2.6f * kBig + 0.13f * r))));
    }
    const float presence = smooth(8.0f, 17.0f, near);
    if (presence < 0.02f) return;
    const V3 shell = side ? V3{0.90f, 0.90f, 0.94f} : V3{0.42f, 0.42f, 0.50f};
    const V4 hc = side ? P.acc[0] : P.acc[1];
    const V3 heart{hc.x, hc.y, hc.z};
    const bool cut = s.wave || s.split;
    Inst I;
    I.pos = v4(at, kBig), I.rot = quatMul(yaw, tilt);
    I.colA = v4(shell, 0.9f + 1.3f * m.bass + 0.5f * m.kick), I.colB = v4(heart, 0);
    I.misc = {cut ? float(side) : 2.0f, presence, 1, 0};
    const u8 pass = cut || presence < 0.999f ? 1 : 0;
    d.mesh.add({Mdl::Stylus, pass, I});
    d.mesh.add({Mdl::ToneArm, pass, I});
    if (side != s.side) return;
    d.light.add({{rim.x, rim.y, 5.5f, 5.5f}, {1, 0, kLight, 0}, v4(heart * ((side ? 0.25f : 0.9f) * (1 - armUp) * (0.6f + m.bass)), 0.8f)});
    if (armUp < 0.05f) {  // where the diamond runs, it throws sparks (or ink)
        const V2 td = V2{-std::sin(a), std::cos(a)} * -dir;
        Burst b{};
        b.pos = {rim.x, 0.25f, rim.y, 0.15f}, b.vel = {td.x * 0.8f - out.x * 0.35f, 0.75f, td.y * 0.8f - out.y * 0.35f, 0.45f};
        b.speed = {2.5f, 8 + 6 * m.level, 0.35f, 0.95f}, b.look = {side ? 0.07f : 0.045f, float(side ? kDrop : kSpark), 0.6f, 2};
        b.n[1] = u32(maxv(2.0f, (6 + 12 * m.level) * quality * d.rate)), b.n[3] = rng_.next();
        b.col[0] = packRgba8(heart, 0.5f), b.col[1] = packRgba8({1, 1, 1}, 0.45f);
        d.bursts.add(b);
        d.pourRipple({{rim.x, rim.y, 1.1f, 1.1f}, {1, 0, kBlob, 0}, {0, -1.1f - 1.4f * m.bass, 0, 0}});
    }
}

}  // namespace rv
