// The look of the two worlds, before there was a game: a scene to tune and to measure.
#include <cstring>

#include "game/content.h"
#include "game/music_state.h"
#include "game/stage.h"
#include "game/ui.h"

namespace rv {

namespace {

V3 rgb(V4 v) { return {v.x, v.y, v.z}; }

class Look final : public Content {
public:
    bool init(const Args& a, const Env& e, const ModelPack& m, const FontPack& f) override {
        a_ = a, env_ = e, models_ = &m;
        ui_.init(&f);
        stage_.start(a.record);
        M.bpm = 122;
        return true;
    }
    void resize(const Env& e) override { env_ = e; }
    void input(const Input&) override {}
    void mix(float* s, int n) override { std::memset(s, 0, size_t(n) * 8); }
    void background(bool) override {}
    void latency(float) override {}
    bool done() const override { return false; }
    int wantTier() override { return -1; }
    void tooSlow() override {}
    bool wantCalm() override { return false; }

    void frame(float dt, Picture& pic) override {
        FrameU& F = pic.f;
        DrawList& D = pic.d;
        const Args& a = a_;
        const ModelPack& models = *models_;
        Stage& stage = stage_;
        Rng& g = rng_;
        ++frame_;
        const int frame = frame_;
        t_ += dt;
        const float t = t_;
        M.beats = double(t) / 60 * 122;
        const float bp = float(fract(M.beats));
        M.kick = std::exp(-bp * 5), M.snare = (int(M.beats) & 1) ? std::exp(-bp * 6) : 0, M.hat = std::exp(-float(fract(M.beats * 2 + 0.5)) * 6);
        M.bass = 0.5f + 0.4f * std::sin(t * 6), M.level = 0.8f, M.chord = 0.5f;
        for (int i = 0; i < 64; ++i) {
            const float x = float(i) / 63;
            const float v = (0.9f - 0.55f * x) * (0.45f + 0.55f * hashf(u32(i * 13 + int(M.beats * 4) * 101))) * (0.65f + 0.35f * M.kick);
            M.spec[i] = damp(M.spec[i], v, 14, dt);
        }
        for (int i = 0; i < 256; ++i) M.wave[i] = 0.55f * std::sin(float(i) * 0.12f + t * 9) + 0.3f * std::sin(float(i) * 0.41f - t * 23) + 0.12f * g.s();
        M.cueCount = 0;
        if (int(M.beats * 4) != int((M.beats - double(dt) / 60 * 122) * 4)) {
            static const u8 kLead[8] = {69, 72, 76, 81, 79, 76, 72, 74};
            M.cues[M.cueCount++] = {0, 0, kLead[int(M.beats * 4) & 7], 1, 0.2f};
        }
        stage.update(dt, M, 0.8f, a.side == 2 ? 1.0f : 0.0f, 0);
        D.clear();
        SideState S;
        S.side = a.side == 1 ? 1 : 0;
        if (a.side == 2) S.split = true, S.normal = norm(V2{1, 0.18f}), S.offset = 0;
        if (a.side == 3) S.wave = true, S.side = 1, S.centre = {-4, 3}, S.radius = 13.5f, S.glow = 1;
        const float needle = float(M.beats) * kTau / 8;
        const V2 ship{2.0f + 5 * std::sin(t * 0.9f), 4.0f + 3 * std::cos(t * 0.7f)};
        const V2 vel{4.5f * std::cos(t * 0.9f), -2.1f * std::sin(t * 0.7f)};
        View V;
        V.at = ground(ship * 0.6f);
        V.eye = V.at + V3{0, 13.2f, 15.4f};
        V.fov = 0.86f, V.shift = 0.20f, V.bend = 0.0042f;
        if (!std::strcmp(a.scene, "low")) V.eye = V.at + V3{0, 6.0f, 24.0f}, V.fov = 0.70f, V.shift = 0;
        if (!std::strcmp(a.scene, "sheet")) V.at = {0, 0.6f, 0}, V.eye = {0, 9, 13}, V.bend = 0, V.fov = 0.62f;
        F = FrameU{};
        F.vp = viewProj(V.eye, V.at, V.fov, float(env_.w) / float(env_.h), V.shift);
        F.invVp = inverse(F.vp);
        stage.draw(F, D, M, V, S, needle, 1, t);

        auto put = [&](Mdl m, V3 p, float yaw, float sc, int side, float glow, V3 shell, V3 heart) {
            Inst I;
            I.pos = v4(p, sc * (std::strcmp(a.scene, "sheet") ? 1.3f : 1.0f));
            I.rot = quatYaw(yaw);
            I.colA = v4(shell, glow), I.colB = v4(heart, 0);
            I.misc = {float(side), 1, 1 + 0.10f * M.kick, 0.8f};
            const bool cut = S.wave || S.split;
            D.mesh.add({m, u8(cut ? 3 : (side == 2 || side == S.side ? 0 : 2)), I});
        };
        const SidePal* P = F.side;
        if (!std::strcmp(a.scene, "sheet")) {
            const int first = a.stage;
            for (int i = 0; i < 21 && first + i < kModels - 1; ++i) {
                const int m = first + i;
                const float cx = float(i % 7) * 2.6f - 7.8f, cz = float(i / 7) * 3.0f - 3.4f;
                const float sc = 1.15f / maxv(models.info[m].radius, 0.2f);
                put(Mdl(m), {cx, 0.35f, cz}, t * 0.6f + 0.6f, sc, 2, 1, rgb(P[S.side].body[0]), rgb(P[S.side].body[1]));
            }
            D.crowd = D.bars = false;
        } else {
            put(Mdl::Ship, ground(ship, 0.75f), angleOf(vel), 1.12f, 2, 1, {0.75f, 0.80f, 0.9f}, rgb(P[S.side].acc[3]) * (S.side ? 1.0f : 1.4f));
            D.light.add({{ship.x, ship.y, 6, 6}, {1, 0, kLight, 0}, v4(rgb(P[0].acc[3]) * 1.3f, 0.9f)});
            const V2 back = norm(vel) * -0.9f;
            D.dye.add({{ship.x + back.x, ship.y + back.y, 0.9f, 0.9f}, {1, 0, kBlob, 0}, v4(rgb(P[S.side].acc[3]) * 0.16f, 0)});
            D.push.add({{ship.x, ship.y, 1.8f, 1.8f}, {1, 0, kBlob, 0}, {vel.x * 0.35f, vel.y * 0.35f, 0, 0}});
            for (int i = 0; i < 46; ++i) {
                const float an = float(i) * 2.399f, r = 7.0f + 17.0f * std::sqrt(hashf(u32(i * 3 + 1)));
                const V2 p{r * std::cos(an), r * std::sin(an)};
                const int kind = i % 9;
                static const Mdl kM[9] = {Mdl::Note, Mdl::Tick, Mdl::Kick, Mdl::Hat, Mdl::Tick, Mdl::Peak, Mdl::Chord, Mdl::Note, Mdl::Wobble};
                const int side = i % 5 == 0 ? 1 : 0;
                put(kM[kind], ground(p, kind == 3 ? 0.9f : 0.12f), std::atan2(ship.y - p.y, ship.x - p.x), 1.0f, side ^ S.side, 1, rgb(P[S.side].body[0]),
                    i % 3 ? rgb(P[S.side].body[1]) : rgb(P[S.side].acc[i % 2]));
                if (side == 0 || S.split || S.wave) D.light.add({{p.x, p.y, 2.6f, 2.6f}, {1, 0, kLight, 0}, v4(rgb(P[S.side].body[1]) * 0.35f, 1.0f)});
            }
            for (int i = 0; i < 26; ++i) {  // bullets on an arc
                const float an = needle - 0.25f - 0.05f * float(i % 13), r = 9 + float(i / 13) * 3.0f + 0.7f * float(i % 13);
                const V3 p{r * std::cos(an), 0.55f, r * std::sin(an)};
                D.sprites.add({v4(p, 0.42f), v4(rgb(P[S.side].danger) * (S.side ? 1.0f : 2.2f), 1), {kBullet, 0, float(i) * 0.1f, 2}});
                D.light.add({{p.x, p.z, 1.4f, 1.4f}, {1, 0, kLight, 0}, v4(rgb(P[0].danger) * 0.5f, 0.4f)});
            }
            if (frame % 6 == 0) {
                const float an = g.f() * kTau, r = 6 + 16 * g.f();
                const V2 p{r * std::cos(an), r * std::sin(an)};
                const V3 c = rgb(P[S.side].acc[g.i(3)]);
                Burst b{};
                b.pos = {p.x, 0.6f, p.y, 0.3f}, b.vel = {0, 2, 0, 2}, b.speed = {3, 15, 0.4f, 1.3f}, b.look = {0.045f, kSpark, 3, 2};
                b.n[1] = 260, b.n[3] = g.next();
                b.col[0] = packRgba8(c, 0.55f), b.col[1] = packRgba8({1, 1, 1}, 0.4f);
                D.bursts.add(b);
                D.dye.add({{p.x, p.y, 2.2f, 2.2f}, {1, 0, kBlob, 0}, v4(c * 1.1f, 0)});
                D.push.add({{p.x, p.y, 5, 5}, {1, 0, kPush, 0}, {14, 0, 0, 0}});
                D.ripple.add({{p.x, p.y, 1.6f, 1.6f}, {1, 0, kBlob, 0}, {-5, -5, 0, 0}});
            }
        }
        if (bp < dt * 122 / 60) D.ripple.add({{0, 0, 3.2f, 3.2f}, {1, 0, kBlob, 0}, {0, 6.5f, 0, 0}});
        if (frame % 2 == 0) {
            Burst b{};
            const float an = g.f() * kTau, r = 24 * std::sqrt(g.f());
            b.pos = {r * std::cos(an), 0.8f, r * std::sin(an), 3.5f}, b.vel = {0, 1, 0, 2}, b.speed = {0.1f, 0.6f, 4, 9}, b.look = {0.030f, kDust, 0, 2};
            b.n[1] = 90, b.n[3] = g.next();
            const V3 c = rgb(P[S.side].acc[g.i(2)]);
            b.col[0] = packRgba8(c, 0.35f), b.col[1] = packRgba8(lerp(c, {1, 1, 1}, 0.5f), 0.25f);
            D.bursts.add(b);
        }
        if (!a.noHud) {
            Ui& ui = ui_;
            ui.begin(&D);
            const V4 ink = S.side ? rgba(0x141c58) : rgba(0xffffff);
            ui.text("RAVEFORM 2", float(env_.w) * 0.5f, 90, 64, kGroove, ink);
            ui.text("EVERY RECORD HAS TWO SIDES  0123456789 (X10) 45% +7/8", float(env_.w) * 0.5f, 170, 22, kText, ink, {kMid, 0.12f});
        }
        pic.ground.dt = dt;
    }

private:
    Args a_;
    Env env_;
    const ModelPack* models_ = nullptr;
    Ui ui_;
    Stage stage_;
    MusicState M;
    Rng rng_{5};
    int frame_ = 0;
    float t_ = 0;
};

}  // namespace

Content* makeLook() { return new Look(); }

}  // namespace rv
