// Everything drawn on the glass. White on side A, ink on side B; one accent from the record in play.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>

#include "build_stamp.h"
#include "game/game.h"
#include "game/platform.h"

namespace rv {

using sim::Phase;
namespace S = snd;

namespace {

float gammaOf(float x) { return std::pow(sat(x), 1.0f / 2.2f); }
V4 shown(V3 c, float a) { return {gammaOf(c.x), gammaOf(c.y), gammaOf(c.z), a}; }

void commas(i64 v, char* out, size_t n) {
    char raw[32];
    std::snprintf(raw, sizeof raw, "%lld", (long long)v);
    const int len = int(std::strlen(raw));
    size_t o = 0;
    for (int i = 0; i < len && o + 2 < n; ++i) {
        if (i && (len - i) % 3 == 0) out[o++] = ',';
        out[o++] = raw[i];
    }
    out[o] = 0;
}

const char* const kGenre[10][2] = {{"MELODIC TECHNO", "PIANO HOUSE"}, {"ACID", "DESERT HOUSE"}, {"DUB TECHNO", "ISLAND"}, {"HARD GROOVE", "GLITCH"}, {"DISCO NOIR", "FRENCH HOUSE"},
                                   {"140 BASS", "RAIN LIQUID"}, {"ELECTRO", "FUTURE POP"}, {"DRUM AND BASS", "HARP AND BREAKS"}, {"TRANCE", "SUN CHOIR"}, {"THE VOID", "THE BLANK"}};
const u32 kCertCol[5] = {0x6a6a78, 0xc9d2de, 0xffc845, 0xe6f3ff, 0x8ff6ff};

}  // namespace

V4 Game::ink(float a) const { return glass_ ? rgba(0x14162e, a) : rgba(0xffffff, a); }
V4 Game::paper(float a) const { return glass_ ? rgba(0xffffff, a) : rgba(0x07060f, a); }
V4 Game::accent(int i, float a) const {
    const SidePal& P = recordLook(w_->setup.record).side[glass_];
    const V4 c = P.acc[i & 3];
    return shown({c.x, c.y, c.z}, a);
}

V4 Game::shownDanger() const {
    const V4 c = recordLook(w_->setup.record).side[glass_].danger;
    return shown({c.x, c.y, c.z}, 1);
}

void Game::hot(int id, float cx, float cy, float w, float h, bool round) {
    if (hotN_ < countOf(hots_)) hots_[hotN_++] = {cx, cy, w, h, id, round};
}

// kind 0 quiet, 1 the main one, 2 only words
bool Game::button(int id, float cx, float cy, float w, float h, const char* text, float size, int kind) {
    const bool down = pressed_ == id;
    const float k = down ? 0.95f : 1.0f;
    const float tw = ui_.width(text, size, kind == 1 ? kGroove : kText, kind == 1 ? 0.0f : 0.10f);
    if (tw > w - h * 0.7f) size *= (w - h * 0.7f) / tw;
    if (kind == 1) {
        const float beat = 1 + 0.018f * m_.kick;
        ui_.shadow(cx, cy, w * beat, h * beat, h * 0.5f, 16 * env_.dp, accent(0, 0.55f));
        ui_.gradient(cx, cy, w * k * beat, h * k * beat, h * 0.5f, down ? ink(1) : accent(1, 1), down ? ink(1) : accent(0, 1), true);
        ui_.text(text, cx, cy, size * k, kGroove, down ? accent(0) : (glass_ ? rgba(0xffffff) : rgba(0x07060f)));
    } else if (kind == 0) {
        ui_.box(cx, cy, w * k, h * k, h * 0.5f, down ? ink(0.95f) : paper(0.46f), ink(down ? 1.0f : 0.55f), 1.4f * env_.dp);
        ui_.text(text, cx, cy, size * k, kText, down ? paper(1) : ink(1), {kMid, 0.10f});
    } else {
        ui_.text(text, cx, cy, size * k, kText, down ? accent(0) : ink(0.9f), {kMid, 0.10f});
    }
    hot(id, cx, cy, w + 10 * env_.dp, h + 10 * env_.dp);
    return down;
}

void Game::tap(int id) {
    if (save_.haptics) platform::haptic(0);
    if (boothTap(id)) return;
    const bool both = link_.state() == net::State::Together;
    switch (id) {
        case 3:
            if (two_) pauseAsk_ = true;  // the same step for both
            else go(Screen::Pause);
            break;
        case 10:  // PLAY: the record last chosen
            if (save_.plays == 0) startRecord(0, sim::Mode::Set, true);
            else crateAt_ = save_.last, crate_ = float(crateAt_), go(Screen::Crate);
            break;
        case 11:
            if (both) {
                if (link_.isHost() && crateAt_ <= save_.reached) sendStart(crateAt_, true);
            } else if (crateAt_ <= save_.reached) startRecord(crateAt_, sim::Mode::Set, true, crateSide_);
            else audio_.shot(S::Deny, 0.4f);
            break;
        case 12: {
            crateSide_ ^= 1;
            sim::In in[2];
            mine().flipWait = 0;
            in[0].flip = true;
            w_->step(in);
            if (mine().side != crateSide_) mine().side = u8(crateSide_);
            break;
        }
        case 13: go(Screen::Settings); break;
        case 18:
            if (platform::updateProgress() < 0) platform::startUpdate();
            break;
        case 14:
            leaveBooth(nullptr);
            go(Screen::Title);
            break;
        case 15: rec_ = rng_.i(10), startRecord(rec_, sim::Mode::After, true); break;
        case 16:
            if (crateAt_ <= save_.reached) startRecord(crateAt_, sim::Mode::Listen, true, crateSide_);
            break;
        case 20:
            if (two_ && resumeAt_ > 0) break;  // it is on its way
            if (two_ && link_.isHost()) resumeAt_ = link_.common(nowSeconds()) + 0.5, link_.say(4, &resumeAt_, sizeof resumeAt_);
            else if (two_) link_.say(3);
            else go(Screen::Play);
            break;
        case 21: {
            const sim::Mode m = mode_;
            if (two_) sendStart(w_->setup.record, false);
            else startRecord(w_->setup.record, m, false);
            break;
        }
        case 22: leaveBooth(nullptr), go(Screen::Title); break;
        case 30: {  // on to the next record, with everything collected
            if (two_) {
                atStart_[0] = w_->p[0], atStart_[1] = w_->p[1];
                if (w_->setup.record < 9) sendStart(w_->setup.record + 1, false);
                else if (link_.isHost()) go(Screen::Crate);
                break;
            }
            atStart_[0] = mine();
            if (mode_ == sim::Mode::After) {
                ++stageN_;
                startRecord((w_->setup.record + 1 + rng_.i(8)) % 10, mode_, false);
            } else if (w_->setup.record < 9) {
                startRecord(w_->setup.record + 1, mode_, false);
            } else {
                go(Screen::Title);
            }
            break;
        }
        case 31:
        case 40:
            if (two_) sendStart(w_->setup.record, false);
            else startRecord(w_->setup.record, mode_, false);
            break;
        case 32:
        case 41: leaveBooth(nullptr), go(Screen::Title); break;
        case 50: go(back_), save_.store(); break;
        case 51: save_.haptics ^= 1; if (save_.haptics) platform::haptic(1); break;
        case 52: save_.calm ^= 1; break;
        case 53:
            save_.quality = save_.quality >= 3 ? -1 : save_.quality + 1;
            if (save_.quality >= 0) wantTier_ = save_.quality;
            else save_.autoTier = -1;  // it finds its own way down again
            break;
        case 54: save_.level = (save_.level + 1) % 3; break;
        case 55: save_.swap ^= 1; break;
        case 56: save_.delay = maxv(-200, save_.delay - 10); break;
        case 57: save_.delay = minv(400, save_.delay + 10); break;
        case 60: case 61: case 62: pick_ = id - 60; break;
        default: break;
    }
}

void Game::slide(int id, float x) {
    for (int k = 0; k < hotN_; ++k)
        if (hots_[k].id == id) {
            const float v = sat((x - (hots_[k].x - hots_[k].w * 0.5f)) / hots_[k].w);
            (id == 100 ? save_.music : save_.effects) = int(v * 100 + 0.5f);
            applyVolumes();
        }
}

// The words turn over with the world behind them: what stands before the sky waits until the wave has climbed it.
void Game::glass(bool sky) { glass_ = sky && eye_.side.wave && eye_.side.radius < 56 ? 1 - eye_.side.side : eye_.side.side; }

void Game::drawUi(Picture& p, float dt) {
    hotN_ = 0;
    glass(false);
    sayT_ += dt;
    if (!hintWaits_) hintT_ = maxv(0.0f, hintT_ - dt);
    (void)p;
    switch (screen_) {
        case Screen::Title: uiTitle(); break;
        case Screen::Crate: uiCrate(); break;
        case Screen::Settings: uiSettings(); break;
        case Screen::Play: uiPlay(), uiSay(); break;
        case Screen::Pause: uiPause(); break;
        case Screen::Result: uiResult(); break;
        case Screen::Over: uiOver(); break;
        case Screen::Booth: uiBooth(); break;
    }
}

// ---- Title ---------------------------------------------------------------------------------------------------------------------------

void Game::uiTitle() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f;
    const float in = easeOutCubic(sat(screenT_ / 0.9f));
    const float size = minv(H * 0.118f, W * 0.050f), y = H * 0.205f - (1 - in) * H * 0.05f;
    // The name, lit from above on one side and inked on the other; the 2 breathes with the kick.
    glass(true);
    const float wName = ui_.width("RAVEFORM", size, kGroove, 0.02f), two = size * (1.32f + 0.05f * m_.kick), wTwo = ui_.width("2", two, kGroove), gap = size * 0.42f;
    const float x0 = cx - (wName + gap + wTwo) * 0.5f;
    TextOpt o;
    o.align = kLeft, o.track = 0.02f, o.glow = glass_ ? 0 : 10 * dp;
    o.fade = glass_ ? accent(0, in) : accent(1, in);
    ui_.text("RAVEFORM", x0, y, size, kGroove, ink(in), o);
    TextOpt t;
    t.align = kLeft, t.glow = glass_ ? 0 : 14 * dp;
    t.fade = accent(glass_ ? 1 : 2, in);
    ui_.text("2", x0 + wName + gap, y - size * 0.10f, two, kGroove, accent(glass_ ? 0 : 1, in), t);
    ui_.text("EVERY RECORD HAS TWO SIDES", cx, y + size * 1.12f, H * 0.021f, kText, ink(in), {kMid, 0.42f, 0, 2 * dp, paper(0.55f * in)});

    const float by = H - 62 * dp - env_.bottom, bh = 56 * dp;
    glass(false);
    // Before the first record: this game flashes, and there is a calm way to play it.
    if (save_.plays == 0) ui_.text("BRIGHT FLASHING LIGHTS. SETTINGS HAS A CALM LIGHT SHOW.", cx, by - 50 * dp, 8.5f * dp, kText, ink(0.95f * in), {kMid, 0.14f, 0, 2 * dp, paper(0.7f * in)});
    button(10, cx, by, 236 * dp, bh, save_.plays ? "PLAY" : "DROP THE NEEDLE", save_.plays ? 20 * dp : 14 * dp, 1);
    button(13, cx + 192 * dp, by, 118 * dp, 42 * dp, "SETTINGS", 10 * dp, 0);
    button(17, cx - 192 * dp, by, 118 * dp, 42 * dp, "B2B", 13 * dp, 0);
    if (save_.reached > 2 || save_.bestSet > 0) button(15, cx - 322 * dp, by, 124 * dp, 42 * dp, "AFTERHOURS", 9.5f * dp, 0);
    if (save_.bestSet > 0) {
        char n[48], s[64];
        commas(save_.bestSet, n, sizeof n);
        std::snprintf(s, sizeof s, "BEST SET  %s", n);
        ui_.text(s, env_.left + 20 * dp, H - 18 * dp - env_.bottom, 8 * dp, kText, ink(0.7f), {kLeft, 0.12f});
    }
    if (platform::updateFound() > RV_BUILD_NUMBER) {  // a newer release: one tap downloads, checks and offers it
        const float got = platform::updateProgress(), x = W - env_.right - 64 * dp, y = 28 * dp + env_.top;
        char n[32];
        if (got >= 0) std::snprintf(n, sizeof n, "%d%%", int(got * 100));
        glass(true);
        button(18, x, y, 100 * dp, 36 * dp, got >= 0 ? n : "UPDATE", 9.5f * dp, 1);
        if (got >= 0) ui_.box(x - 44 * dp * (1 - got), y + 25 * dp, maxv(88 * dp * got, 2.0f), 3 * dp, 1.5f * dp, accent(1));
        glass(false);
    }
    ui_.text("HEADPHONES ON", W - env_.right - 20 * dp, H - 18 * dp - env_.bottom, 8 * dp, kText, ink(0.7f), {kRight, 0.12f});
}

// ---- The crate --------------------------------------------------------------------------------------------------------------------------

void Game::uiCrate() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f, cy = H * 0.375f;
    const float step = H * 0.60f;
    for (int pass = 0; pass < 2; ++pass)  // the middle one last, on top
        for (int i = 0; i < 10; ++i) {
            const float off = float(i) - crate_, a = std::fabs(off);
            if (a > 2.6f || (pass == 0) == (a < 0.5f)) continue;
            const float k = 1 - 0.34f * sat(a), r = H * 0.245f * k, x = cx + off * step * (1 - 0.10f * a), alpha = 1 - 0.55f * sat(a - 0.6f), ry = cy + 0.05f * H * sat(a);
            const RecordLook& L = recordLook(i);
            const bool open = i <= save_.reached;
            const SidePal& P = L.side[crateSide_];
            const V4 c0 = shown({P.acc[0].x, P.acc[0].y, P.acc[0].z}, alpha), c1 = shown({P.acc[1].x, P.acc[1].y, P.acc[1].z}, alpha);
            const V4 vinyl = crateSide_ ? rgba(0xe9e4de, alpha) : rgba(0x0c0b14, alpha);
            ui_.shadow(x, ry + r * 0.08f, r * 2.1f, r * 2.1f, r * 1.05f, 22 * dp, rgba(0x000000, (crateSide_ ? 0.20f : 0.55f) * alpha));
            ui_.record(x, ry, r, a < 0.5f ? float(clock_) * kTau / 8 : float(i), vinyl, open ? c0 : rgba(0x555560, alpha), 0.36f, float(i) * 0.1f, crateSide_ ? 1.0f : 0.55f);
            ui_.arc(x, ry, r + 3 * dp, 0, 1, 1.6f * dp, open ? c1 : ink(0.25f * alpha));
            char n[8];
            std::snprintf(n, sizeof n, "%d", i + 1);
            ui_.text(n, x, ry - r * 0.21f, r * 0.115f, kGroove, crateSide_ ? rgba(0xffffff, alpha) : rgba(0x07060f, alpha));
            if (save_.cert[i]) {  // its certification, as a seal
                const float sx = x + r * 0.72f, sy = ry + r * 0.72f;
                ui_.box(sx, sy, r * 0.44f, r * 0.44f, r * 0.22f, rgba(kCertCol[save_.cert[i]], alpha), rgba(0x101018, 0.8f * alpha), 1.4f * dp);
                static const char* kC[] = {"", "S", "G", "P", "D"};
                ui_.text(kC[save_.cert[i]], sx, sy, r * 0.17f, kGroove, rgba(0x14141c, alpha));
            }
        }
    const int i = clampv(crateAt_, 0, 9);
    const S::Song& s = S::song(i + 1);
    const bool open = i <= save_.reached;
    const float ty = H * 0.700f;
    ui_.text(s.title, cx, ty, 24 * dp, kGroove, ink(1), {kMid, 0.02f});
    char line[96], num[40];
    std::snprintf(line, sizeof line, "SIDE %c  %s  %d BPM", "AB"[crateSide_], kGenre[i][crateSide_], int(s.bpm));
    ui_.text(line, cx, ty + 27 * dp, 9.5f * dp, kText, accent(glass_ ? 0 : 1), {kMid, 0.16f, 0, 1.6f * dp, paper(0.5f)});
    if (save_.best[i] > 0) {
        commas(save_.best[i], num, sizeof num);
        std::snprintf(line, sizeof line, "%s  BEST %s", certName(save_.cert[i]), num);
        ui_.text(line, cx, H * 0.065f + env_.top, 9 * dp, kText, ink(0.85f), {kMid, 0.14f});
    } else if (!open) {
        ui_.text("FINISH THE RECORD BEFORE IT", cx, H * 0.065f + env_.top, 9 * dp, kText, ink(0.85f), {kMid, 0.14f});
    }
    const float by = H - 36 * dp - env_.bottom;
    const bool both = link_.state() == net::State::Together;
    if (both) ui_.text(link_.isHost() ? "DJ 1  -  YOU CHOOSE" : "DJ 2  -  SIDE B IS YOURS", cx, H * 0.065f + env_.top + 16 * dp, 9.5f * dp, kText, accent(1), {kMid, 0.2f, 0, 1.6f * dp, paper(0.5f)});
    if (both && !link_.isHost()) {
        ui_.text(startDue_ ? "HERE IT COMES" : "DJ 1 CHOOSES THE RECORD", cx, by, 12 * dp, kText, ink(0.7f + 0.3f * std::sin(time_ * 3)), {kMid, 0.2f});
        button(14, env_.left + 62 * dp, 34 * dp + env_.top, 88 * dp, 36 * dp, "LEAVE", 10 * dp, 0);
        return;
    }
    button(11, cx, by, 220 * dp, 48 * dp, open ? "DROP THE NEEDLE" : "NOT YET", 13 * dp, open ? 1 : 0);
    button(12, cx + 196 * dp, by, 126 * dp, 42 * dp, crateSide_ ? "FLIP TO A" : "FLIP TO B", 10 * dp, 0);
    if (open && !both) button(16, cx - 196 * dp, by, 126 * dp, 42 * dp, "LISTEN", 10 * dp, 0);
    button(14, env_.left + 62 * dp, 34 * dp + env_.top, 88 * dp, 36 * dp, "BACK", 10 * dp, 0);
}

// ---- Settings ----------------------------------------------------------------------------------------------------------------------------------

void Game::uiSettings() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f;
    ui_.box(cx, H * 0.5f, W, H, 0, paper(0.62f));
    ui_.text("SETTINGS", cx, 40 * dp + env_.top, 20 * dp, kGroove, ink(1));
    char build[40];
    std::snprintf(build, sizeof build, "%s  BUILD %d", RV_VERSION, RV_BUILD_NUMBER);
    ui_.text(build, W - env_.right - 20 * dp, 34 * dp + env_.top, 8 * dp, kText, ink(0.6f), {kRight, 0.12f});
    // Two columns: what is heard and felt, what is seen and done.
    const float gap = 44 * dp, cw = minv((W - env_.left - env_.right - 48 * dp - gap) * 0.5f, 380 * dp);
    float x0 = cx - gap * 0.5f - cw, y = 112 * dp;
    const float step = 62 * dp;
    auto label = [&](const char* t) { ui_.text(t, x0, y, 10.5f * dp, kText, ink(1), {kLeft, 0.10f}); };
    auto bar = [&](int id, int v) {
        const float bw = cw * 0.56f, bx = x0 + cw - bw * 0.5f;
        ui_.box(bx, y, bw, 8 * dp, 4 * dp, ink(0.22f));
        ui_.gradient(bx - bw * 0.5f * (1 - float(v) / 100), y, maxv(bw * float(v) / 100, 1.0f), 8 * dp, 4 * dp, accent(0), accent(1), true);
        ui_.box(bx - bw * 0.5f + bw * float(v) / 100, y, 24 * dp, 24 * dp, 12 * dp, pressed_ == id ? accent(1) : ink(1), paper(0.8f), 2 * dp);
        hot(id, bx, y, bw, 44 * dp);
        y += step;
    };
    auto choice = [&](int id, const char* v) {
        const float bw = cw * 0.42f;
        button(id, x0 + cw - bw * 0.5f, y, bw, 40 * dp, v, 10 * dp, 0);
        y += step;
    };
    static const char* kLv[] = {"CHILL", "CLUB", "WAREHOUSE"};
    static const char* kQ[] = {"AUTO", "LOW", "MEDIUM", "HIGH", "ULTRA"};
    label("MUSIC"), bar(100, save_.music);
    label("EFFECTS"), bar(101, save_.effects);
    label("SOUND DELAY");
    {
        char v[24];
        std::snprintf(v, sizeof v, save_.delay ? "%+d MS" : "AUTO", save_.delay);
        const float bw = cw * 0.56f, bx = x0 + cw - bw * 0.5f;
        button(56, bx - bw * 0.5f + 22 * dp, y, 44 * dp, 40 * dp, "-", 13 * dp, 0);
        button(57, bx + bw * 0.5f - 22 * dp, y, 44 * dp, 40 * dp, "+", 13 * dp, 0);
        ui_.text(v, bx, y, 10.5f * dp, kText, ink(1), {kMid, 0.08f});
        y += step;
    }
    label("VIBRATION"), choice(51, save_.haptics ? "ON" : "OFF");
    x0 = cx + gap * 0.5f, y = 112 * dp;
    label("HOW HARD"), choice(54, kLv[save_.level]);
    label("PICTURE"), choice(53, kQ[save_.quality + 1]);
    label("LIGHT SHOW"), choice(52, save_.calm ? "CALM" : "FULL");
    label("STICKS"), choice(55, save_.swap ? "SWAPPED" : "NORMAL");
    button(50, env_.left + 62 * dp, 34 * dp + env_.top, 88 * dp, 36 * dp, "BACK", 10 * dp, 0);
    ui_.text("A FLASH SHOULD MEET ITS BEAT. IF THE SOUND COMES LATE, ADD DELAY.", cx, H - env_.bottom - 22 * dp, 8 * dp, kText, ink(0.7f), {kMid, 0.12f});
}

// ---- In play --------------------------------------------------------------------------------------------------------------------------------------

void Game::uiPlay() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f;
    const sim::Player& q = mine();
    const float left = env_.left + 20 * dp, right = W - env_.right - 20 * dp;
    // Score and what a kill is worth now.
    glass(true);
    const i64 sum = total();
    scoreShown_ += (double(sum) - scoreShown_) * 0.22;
    char n[48], num[48];
    commas(i64(scoreShown_ + 0.5), n, sizeof n);
    if (std::fabs(double(sum) - scoreShown_) < 2) commas(sum, n, sizeof n);
    if (mode_ != sim::Mode::Listen) {
        ui_.text(n, left, 26 * dp + env_.top, 14 * dp, kGroove, ink(1), {kLeft, 0.02f});
        // The chain: what everything is worth now. It swells as it grows, and turns to danger's colour when a hit halves it.
        const double was = chainShown_;
        chainShown_ += (double(q.chain) - chainShown_) * (double(q.chain) < chainShown_ ? 0.10 : 0.35);
        if (std::fabs(double(q.chain) - chainShown_) < 1.5) chainShown_ = double(q.chain);
        chainPop_ = maxv(damp(chainPop_, 0, 7, 0.016f), sat(float(chainShown_ - was) * 0.12f));
        commas(1 + i64(chainShown_ + 0.5), num, sizeof num);
        std::snprintf(n, sizeof n, "X%s", num);
        const float cs = (12.5f + 2.2f * chainPop_) * dp;
        ui_.text(n, left, 50 * dp + env_.top, cs, kGroove, double(q.chain) < chainShown_ ? shownDanger() : accent(glass_ ? 0 : 1), {kLeft, 0.02f});
        const float cw = maxv(ui_.width(n, 12.5f * dp, kGroove, 0.02f) + 14 * dp, 48 * dp);
        for (int i = 0; i < (w_->players > 1 ? 0 : q.rewinds); ++i) {  // rewinds held: two arrows back
            const float x = left + cw + float(i) * 24 * dp;
            ui_.text("<<", x, 50 * dp + env_.top, 9 * dp, kText, ink(0.9f), {kLeft, -0.35f});
        }
        // Notes gathered toward the next cut.
        const float full = q.owed > 0 || w_->trio[me_].open ? 1.0f : sat(q.xp / q.need()), bw = 104 * dp, by = 71 * dp + env_.top;
        xpShown_ = full < xpShown_ - 0.3f ? full : xpShown_ + (full - xpShown_) * 0.2f;
        ui_.box(left + bw * 0.5f, by, bw, 5 * dp, 2.5f * dp, ink(0.22f));
        if (xpShown_ > 0.02f) ui_.box(left + bw * xpShown_ * 0.5f, by, maxv(bw * xpShown_, 5 * dp), 5 * dp, 2.5f * dp, full >= 1 ? accent(2, 0.65f + 0.35f * m_.kick) : accent(glass_ ? 1 : 3));
        std::snprintf(n, sizeof n, "CUT %d", q.level + 1);
        ui_.text(n, left + bw + 8 * dp, by, 7 * dp, kText, ink(0.75f), {kLeft, 0.12f});
    }
    // What plays just now, and for how long; and the names of the singles that lie on the record.
    if (mode_ != sim::Mode::Listen) {
        float y = 90 * dp + env_.top;
        for (int k = 0; k < sim::kSingles; ++k) {
            if (q.single[k] <= 0) continue;
            const V4 c = shown(singleColour(k, glass_), 1);
            const float w = 104 * dp, u = q.single[k] / sim::kSingle[k].beats;
            ui_.text(sim::kSingle[k].name, left, y, 8 * dp, kGroove, c, {kLeft, 0.04f, 0, 1.8f * dp, paper(0.7f)});
            ui_.box(left + w * 0.5f, y + 9.5f * dp, w, 3 * dp, 1.5f * dp, ink(0.2f)), ui_.box(left + w * u * 0.5f, y + 9.5f * dp, maxv(w * u, 3 * dp), 3 * dp, 1.5f * dp, c);
            y += 24 * dp;
        }
        for (const sim::Pickup& c : w_->pick) {
            V2 px;
            if (!c.on || c.kind < sim::kSingleAt || !onScreen(ground(c.pos, 0), px)) continue;
            ui_.text(sim::kSingle[c.kind - sim::kSingleAt].name, px.x, px.y + 34 * dp, 9 * dp, kGroove, ink(1), {kMid, 0.04f, 0, 3 * dp, paper(0.8f)});  // under its ring: over the others stand the cuts' signs
        }
    }
    // The groove along the top: how far the record has played, or how much is left of the headliner.
    const float gw = W * 0.30f, gy = 22 * dp + env_.top;
    if (w_->phase == Phase::Boss || w_->phase == Phase::BossIn) {
        const float hp = sat(w_->boss.hp / maxv(w_->boss.hpMax, 1.0f));
        ui_.text(sim::kRecord[w_->setup.record].boss, cx, gy + 18 * dp, 8.5f * dp, kGroove, ink(1), {kMid, 0.06f});
        ui_.box(cx, gy, gw, 7 * dp, 3.5f * dp, paper(0.55f), ink(0.5f), 1 * dp);
        const V4 dc = recordLook(w_->setup.record).side[glass_].danger;
        if (hp > 0) ui_.box(cx - gw * 0.5f * (1 - hp), gy, maxv(gw * hp, 7 * dp), 7 * dp, 3.5f * dp, shown(lerp(V3{dc.x, dc.y, dc.z}, V3{1, 1, 1}, w_->boss.flash * 0.6f), 1));
        for (float m : {0.33f, 0.68f}) ui_.box(cx - gw * 0.5f + gw * m, gy, 1.5f * dp, 11 * dp, 0, ink(0.7f));
    } else if (w_->phase == Phase::Part1 || w_->phase == Phase::Part2) {
        const float u = float(sat(float((w_->beat - w_->start) / maxv(w_->phaseEnd - w_->start, 1.0)))), all = (w_->phase == Phase::Part2 ? 0.5f : 0.0f) + 0.5f * u;
        if (mode_ != sim::Mode::Listen) {
            ui_.box(cx, gy, gw, 2.5f * dp, 1.2f * dp, ink(0.28f));
            // The song's form can be read ahead, as in the first game: it climbs in four steps, then it drops.
            const double from = w_->rising || w_->own ? w_->riseFrom : (w_->dir.riseAt >= 0 ? w_->dir.riseAt : -1), span = maxv(w_->phaseEnd - w_->start, 1.0);
            for (int half = 0; half < 2; ++half) {
                const bool now = half == (w_->phase == Phase::Part2);
                if (now ? from < 0 : half == 0) continue;  // (behind us)
                const float a = now ? float((from - w_->start) / span) : 0.5f, d = now ? float(16 / span) : 1.0f / 6, x0 = cx - gw * 0.5f + gw * 0.5f * float(half);
                for (int k = 0; k < 4; ++k) {
                    const float h = (4.0f + 2.2f * float(k)) * dp, w = gw * 0.5f * d / 4;
                    ui_.box(x0 + gw * 0.5f * a + w * (float(k) + 0.5f), gy, w - 1.5f * dp, h, 1.2f * dp, accent(glass_ ? 0 : 1, now && w_->rising ? 0.95f : 0.55f));
                }
                const float x1 = x0 + gw * 0.5f * (a + d), wd = x0 + gw * 0.5f - x1;
                ui_.box(x1 + wd * 0.5f, gy, wd - 2 * dp, 11 * dp, 3 * dp, accent(2, now && w_->dropping ? 0.70f + 0.30f * m_.kick : 0.62f));
            }
            ui_.box(cx - gw * 0.5f + gw * all * 0.5f, gy, maxv(gw * all, 2.0f), 2.5f * dp, 1.2f * dp, ink(0.95f));
            const double left = (w_->rising || w_->building ? w_->dropFrom : from) - w_->beat;
            if (w_->rising || w_->building) {
                char t[32];
                const int bars = int(std::ceil(left / 4 - 0.01));
                if (bars > 1) std::snprintf(t, sizeof t, "DROP IN %d", bars), ui_.text(t, cx, gy + 19 * dp, 9.5f * dp, kGroove, ink(1), {kMid, 0.08f, 0, 2.6f * dp, paper(0.75f)});
            }
            ui_.box(cx - gw * 0.5f + gw * all, gy, 9 * dp, 9 * dp, 4.5f * dp, accent(glass_ ? 0 : 1), ink(1), 1.4f * dp);
            ui_.box(cx, gy, 2 * dp, 9 * dp, 0, ink(0.5f)), ui_.box(cx + gw * 0.5f, gy, 2 * dp, 13 * dp, 0, ink(0.8f));
        }
    }
    if (w_->building && mode_ != sim::Mode::Listen) {
        const double left = w_->dropFrom - w_->beat;
        const int n2 = int(std::ceil(left - 0.02));
        if (n2 >= 1 && n2 <= 3) {
            const float ph = float(double(n2) - left);  // 0 as the number falls
            char t[8];
            std::snprintf(t, sizeof t, "%d", n2);
            ui_.text(t, cx, H * 0.53f, (74 + 46 * std::exp(-7 * maxv(ph, 0.0f))) * dp, kGroove, accent(glass_ ? 0 : 2, 0.92f * (1 - 0.75f * sat(ph))), {kMid, 0, 14 * dp});
        }
    }
    glass(false);
    if (w_->players > 1) uiPartner();
    if (stall_ > 0.35f) ui_.text("WAITING FOR THE OTHER DJ", cx, H * 0.5f, 13 * dp, kText, ink(1), {kMid, 0.2f, 0, 2.4f * dp, paper(0.8f)});
    uiTrio();
    // The sticks, where the thumbs are.
    const float R = 15.0f * dp * 1.9f;
    for (const Stick* s : {&move_, &aim_}) {
        if (!s->on) continue;
        if (s == &aim_ && len(s->at - s->from) < R * 0.22f) continue;
        ui_.arc(s->from.x, s->from.y, R + 6 * dp, 0, 1, 1.4f * dp, ink(0.35f));
        const V2 d = s->at - s->from;
        ui_.box(s->from.x + d.x, s->from.y + d.y, 40 * dp, 40 * dp, 20 * dp, ink(0.22f), ink(0.6f), 1.4f * dp);
    }
    const bool swap = save_.swap != 0;
    auto bx = [&](float fromRight) { return swap ? env_.left + fromRight : W - env_.right - fromRight; };
    // Both buttons stand above and beside the place where the aiming thumb lands, a button's width clear of it, as in the first game.
    // FLIP: both sides of the record in one button. A ring closes on it every beat: press as they meet.
    const bool calm = w_->phase == Phase::Pick1 || w_->phase == Phase::Pick2;  // (nothing to flip from: the signs get the room)
    if (!calm) {
        const float x = bx(112 * dp), y = H - env_.bottom - 218 * dp, r = 40 * dp * (pressed_ == 1 ? 0.92f : 1.0f) * (1 + 0.035f * m_.kick);
        const float ph = float(fract(clock_));
        const bool ready = q.flipWait <= 0 && !w_->building;
        const SidePal* pal = recordLook(w_->setup.record).side;
        const V4 a = shown(lerp(V3{pal[0].acc[0].x, pal[0].acc[0].y, pal[0].acc[0].z}, V3{0.01f, 0.01f, 0.03f}, 0.55f), 1), b = rgba(0xf4efe9);
        ui_.shadow(x, y + 3 * dp, r * 2, r * 2, r, 14 * dp, rgba(0x000000, 0.35f));
        ui_.sides(x, y, r, float(q.side) * kPi + (q.flipWait > 1.6f ? (2 - q.flipWait) * kPi : 0.0f) - 0.6f, float(clock_) * kTau * 0.25f, 0.55f + 0.6f * m_.level, a, b, ready ? 0.9f : 0.3f, 2.4f * dp, ready ? 0.95f : 0.35f);
        if (!ready) ui_.arc(x, y, r + 5 * dp, 0, 1 - q.flipWait / 2, 3 * dp, ink(0.9f));
        else {
            const float near = ph < 0.5f ? ph : 1 - ph;
            ui_.arc(x, y, r + 5 * dp + 26 * dp * (1 - ph), 0, 1, 2.2f * dp, ph > 0.35f ? accent(glass_ ? 0 : 1, 0.25f + 0.65f * ph) : ink(0.10f));
            if (near < 0.13f) ui_.arc(x, y, r + 5 * dp, 0, 1, 3.4f * dp, ink(0.9f), 6 * dp);
        }
        ui_.text("FLIP", x, y, 11.5f * dp, kGroove, rgba(0xffffff), {kMid, 0.04f, 0, 3.2f * dp, rgba(0x0a0a18, 0.85f)});
        hot(1, x, y, r * 2.35f, r * 2.35f, true);
    }
    // DROP: fills with the crowd's hype. (LISTEN gives it away.)
    if (!calm) {
        const float x = bx(206 * dp), y = H - env_.bottom - 156 * dp, full = q.hype >= 1 && !w_->building && !w_->dropping ? 1.0f : 0.0f;
        const float r = (w_->dropping ? 26.0f : lerp(25.0f, 35.0f, dropGlow_)) * dp * (pressed_ == 2 ? 0.92f : 1.0f) * (1 + (full > 0 ? 0.10f : 0.02f) * m_.kick);  // small until it is ready
        dropGlow_ = damp(dropGlow_, full, 8, 0.016f);
        if (dropGlow_ > 0.02f) ui_.shadow(x, y, r * 2.3f, r * 2.3f, r * 1.15f, (18 + 14 * m_.kick) * dp, accent(2, 0.85f * dropGlow_));
        ui_.box(x, y, r * 2, r * 2, r, full > 0 ? accent(2) : paper(0.55f), ink(full > 0 ? 1.0f : 0.35f), 1.6f * dp);
        const float v = w_->dropping ? float(sat(float((w_->dropTo - w_->beat) / maxv(w_->dropTo - w_->dropFrom, 1.0)))) : q.hype;
        ui_.arc(x, y, r + 6 * dp, 0, 1, 4.5f * dp, ink(0.16f));
        if (v > 0.004f) ui_.arc(x, y, r + 6 * dp, 0, v, 4.5f * dp, full > 0 ? ink(1) : accent(glass_ ? 0 : 1), full > 0 ? 6 * dp : 0);
        ui_.text("DROP", x, y, lerp(7.4f, 10.0f, dropGlow_) * dp, kGroove, full > 0 ? (glass_ ? rgba(0xffffff) : rgba(0x07060f)) : ink(0.75f), {kMid, 0.03f});
        hot(2, x, y, r * 2.5f, r * 2.5f, true);
    }
    // Pause.
    glass(true);
    {
        const float x = right - 8 * dp, y = 28 * dp + env_.top;
        ui_.box(x, y, 38 * dp, 38 * dp, 19 * dp, pressed_ == 3 ? ink(0.9f) : paper(0.40f), ink(0.5f), 1.3f * dp);
        for (float s : {-1.0f, 1.0f}) ui_.box(x + s * 4.5f * dp, y, 3.6f * dp, 14 * dp, 1.2f * dp, pressed_ == 3 ? paper(1) : ink(1));
        hot(3, x, y, 56 * dp, 56 * dp);
    }
    // What to do, said once.
    if (mode_ == sim::Mode::Set) {
        const double in = w_->beat - w_->start;
        // Part 1: who fires, what falls, the other side, the climb. Part 2: the needle, the singles, the second thumb.
        if (w_->phase == Phase::LeadIn && in > 4) hint(0, "LEFT THUMB FLIES. YOUR SHIP FIRES:|ITS SHOTS PLAY THE TUNE.", 6);
        if (w_->phase == Phase::Part1) {
            if (w_->rising) hint(3, "THE SONG CLIMBS, THE SWARM GATHERS.|PRESS DROP, OR LET THE SONG DO IT.", 7, true);
            else if (in > 6 && q.chain > 4 && !w_->dropping) hint(6, "THEY DROP NOTES. GATHER THEM:|ENOUGH OF THEM MAKE A CUT.", 5);
            if (in > 15 && in < 27 && q.flips == 0) hint(2, "FLIP THE RECORD TO THE OTHER SIDE.|ON THE BEAT IS BEST.", 7);
        }
        if (w_->phase == Phase::Part2 && !w_->rising && !w_->dropping) {
            for (const sim::Pickup& c : w_->pick)
                if (c.on && c.kind >= sim::kSingleAt) hint(7, "A SINGLE LIES ON THE RECORD.|FLY OVER IT.", 6);
            if (in > 4) hint(1, "THE NEEDLE PLAYS THE RECORD.|WHAT IT TOUCHES FIRES.", 5);
            if (in > 26) hint(4, "AIM WITH THE RIGHT THUMB|AND YOU FIRE TWICE AS FAST.", 6);
            if (q.flips == 0) hint(2, "FLIP THE RECORD TO THE OTHER SIDE.|ON THE BEAT IS BEST.", 8);
        }
    }
    // Below, or above where a sign stands below; with signs in both places they wait (drawUi stops their time).
    const float hh = 74 * dp, low = H - env_.bottom - hh, high = env_.top + 38 * dp;
    const bool below = signs_[0] < low - 4 * dp, above = signs_[1] > high + hh;
    hintWaits_ = !below && !above;
    if (hintT_ > 0 && !hintWaits_) {
        const float a = sat(hintT_ * 2), size = 9 * dp, x = cx - (swap ? -58 : 58) * dp;
        char l1[96], l2[96] = "";
        std::snprintf(l1, sizeof l1, "%s", hint_);
        if (char* br = std::strchr(l1, '|')) *br = 0, std::snprintf(l2, sizeof l2, "%s", br + 1);
        const float w = maxv(ui_.width(l1, size, kText, 0.10f), ui_.width(l2, size, kText, 0.10f)) + 40 * dp, h = (l2[0] ? 48.0f : 32.0f) * dp, y = below ? H - env_.bottom - 16 * dp - h * 0.5f : high + 6 * dp + h * 0.5f;
        ui_.box(x, y, w, h, 16 * dp, paper(0.74f * a), ink(0.45f * a), 1.2f * dp);
        ui_.text(l1, x, l2[0] ? y - 8.5f * dp : y, size, kText, ink(a), {kMid, 0.10f});
        if (l2[0]) ui_.text(l2, x, y + 8.5f * dp, size, kText, ink(a), {kMid, 0.10f});
    }
}

// A cut's sleeve: two inks and a print of its own.
void Game::sleeve(int cut, float cx, float cy, float s, float turn, float alpha) {
    if (cut >= sim::kMashAt) {  // two sleeves in a frame of gold
        const sim::MashDef& m = sim::kMash[cut - sim::kMashAt];
        const float g = 0.5f + 0.5f * std::sin(time_ * 5);
        ui_.shadow(cx, cy, s * 1.12f, s * 1.12f, 8 * env_.dp, 12 * env_.dp, rgba(0xffc030, (0.45f + 0.35f * g) * alpha));
        ui_.gradient(cx, cy, s * 1.14f, s * 1.14f, 8 * env_.dp, rgba(0xffe9a0, alpha), rgba(0xe08a10, alpha), false);
        sleeve(int(m.a), cx - s * 0.17f, cy - s * 0.17f, s * 0.66f, turn, alpha);
        sleeve(int(m.b), cx + s * 0.17f, cy + s * 0.17f, s * 0.66f, turn, alpha);
        return;
    }
    const sim::CutDef& c = sim::kCut[cut];
    const V4 a = rgba(c.colA, alpha), b = rgba(c.colB, alpha);
    V4 mix2 = {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f, alpha};
    ui_.gradient(cx, cy, s, s, 6 * env_.dp, a, mix2, false);
    const float r = s * 0.5f;
    const int kind = cut % 8;
    const float t = turn;
    switch (kind) {
        case 0: for (int i = 0; i < 5; ++i) ui_.box(cx - r * 0.56f + r * 0.28f * float(i), cy + r * 0.05f * std::sin(t + float(i)), r * 0.13f, r * (0.5f + 0.9f * std::fabs(std::sin(t * 0.7f + float(i) * 1.1f))), r * 0.06f, b); break;
        case 1: for (int i = 0; i < 4; ++i) ui_.arc(cx, cy, r * (0.80f - 0.19f * float(i)), 0, 1, r * 0.07f, b); break;
        case 2: for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) ui_.box(cx + r * 0.52f * float(i - 1), cy + r * 0.52f * float(k - 1), r * 0.36f, r * 0.36f, ((i + k + int(t)) & 1) ? r * 0.18f : r * 0.04f, ((i * 3 + k + int(t * 2)) % 4) ? b : rgba(0xffffff, alpha)); break;
        case 3: for (int i = 0; i < 9; ++i) ui_.arc(cx, cy, r * 0.82f, float(i) / 9 + t * 0.02f, float(i) / 9 + 0.05f + t * 0.02f, r * 0.62f, b); break;
        case 4: ui_.box(cx + r * 0.16f, cy - r * 0.10f, r * 1.0f, r * 1.0f, r * 0.5f, b), ui_.box(cx - r * 0.20f, cy + r * 0.14f, r * 0.8f, r * 0.8f, r * 0.4f, a, rgba(0xffffff, alpha), 1.5f * env_.dp); break;
        case 5: for (int i = 0; i < 6; ++i) ui_.box(cx, cy - r * 0.66f + r * 0.26f * float(i), r * (1.5f - 0.22f * float(i)), r * 0.10f, r * 0.05f, b); break;
        case 6: ui_.sides(cx, cy, r * 0.74f, t * 0.5f, t * 2, 0.9f, a, b, 0.4f, 0, 0); break;
        default: ui_.record(cx, cy, r * 0.80f, t, {b.x * 0.5f, b.y * 0.5f, b.z * 0.5f, alpha}, a, 0.38f, float(cut) * 0.13f, 0.7f); break;
    }
}

int Game::words(const char* t, float x, float y, float size, float wide, float step, V4 col, const TextOpt& o) {
    char line[64];
    int lines = 0;
    while (*t) {
        int best = 0;
        for (int n = 0;; ++n) {
            if (t[n] == ' ' || t[n] == 0) {
                std::snprintf(line, sizeof line, "%.*s", minv(n, 63), t);
                if (ui_.width(line, size, kText, o.track) > wide && best) break;
                best = n;
            }
            if (t[n] == 0) break;
        }
        std::snprintf(line, sizeof line, "%.*s", minv(best, 63), t);
        if (col.w > 0) ui_.text(line, x, y + step * float(lines), size, kText, col, o);  // (only counted, else)
        ++lines;
        t += best;
        while (*t == ' ') ++t;
    }
    return lines;
}

// The three cuts on the record round the ship: what they are, written over their rings.
void Game::uiTrio() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f;
    const bool calm = w_->phase == Phase::Pick1 || w_->phase == Phase::Pick2;
    const sim::Trio& T = w_->trio[me_];
    signs_[0] = -1e9f, signs_[1] = 1e9f;
    if (calm) {
        const bool wait = w_->chosen[me_] && w_->players > 1 && other().here && !w_->chosen[me_ ^ 1];
        if (wait) ui_.text("THE OTHER DJ IS CHOOSING", cx, 58 * dp + env_.top, 12 * dp, kText, ink(0.9f), {kMid, 0.2f, 0, 2 * dp, paper(0.7f)});
        else if (T.open) ui_.text("FLY INTO THE CUT YOU WANT", cx, 58 * dp + env_.top, 15 * dp, kGroove, ink(1), {kMid, 0.03f, 0, 2.4f * dp, paper(0.7f)});
    }
    if (!T.open || mine().down || rewind_ > 0) return;
    const float in = easeOutBack(sat(float(w_->beat - T.from) * 1.5f), 1.4f), wide = (calm ? 168.0f : 132.0f) * dp, size = (calm ? 7.4f : 6.8f) * dp, step = size * 1.5f;
    const V4 gold = glass_ ? rgba(0x9a5a00) : rgba(0xffd050);
    struct Sign { int c = -1; bool mash = false; const char* title = ""; char t[128], with[64]; float x = 0, top = 0, s = 0, name = 0, tall = 0; } sign[3];
    for (int k = 0; k < 3; ++k) {
        Sign& g = sign[k];
        const int c = w_->offer[me_][k];
        V2 px;
        if (c < 0 || !onScreen(ground(T.at[k], 0), px)) continue;
        g.c = c, g.mash = c >= sim::kMashAt, g.with[0] = 0;
        if (g.mash) {
            const sim::MashDef& M = sim::kMash[c - sim::kMashAt];
            g.title = M.name;
            std::snprintf(g.t, sizeof g.t, "%s", M.brief), std::snprintf(g.with, sizeof g.with, "%s + %s", sim::kCut[int(M.a)].name, sim::kCut[int(M.b)].name);
        } else {
            const sim::CutDef& C = sim::kCut[c];
            const int lv = mine().cut[c];
            g.title = C.name;
            if (calm && lv > 0 && sim::Cut(c) != sim::Cut::Rewind) std::snprintf(g.t, sizeof g.t, "%s: %s", C.brief, C.what[minv(lv, 2)]);
            else std::snprintf(g.t, sizeof g.t, "%s", calm ? C.what[0] : C.brief);
            for (int m = 0; m < sim::kMashes; ++m) {  // what it goes together with, once the other half is aboard
                const sim::MashDef& q = sim::kMash[m];
                if ((int(q.a) != c && int(q.b) != c) || mine().has(sim::Mash(m))) continue;
                const sim::Cut o = int(q.a) == c ? q.b : q.a;
                if (mine().lv(o) > 0) std::snprintf(g.with, sizeof g.with, "+ %s = %s", sim::kCut[int(o)].name, q.name);
            }
        }
        g.s = (calm ? 50.0f : 38.0f) * dp * in * (1 + 0.25f * sat(T.hold[k] / sim::kOrbHold)), g.name = (calm ? 10.5f : 9.0f) * (g.mash ? 1.15f : 1.0f) * dp;
        g.tall = g.s + g.name * 1.9f + step * float(words(g.t, 0, 0, size, wide, step, {0, 0, 0, 0}, {kMid, 0.04f}) + words(g.with, 0, 0, size * 0.92f, wide, step, {0, 0, 0, 0}, {kMid, 0.04f})) + 9 * dp;
        g.x = px.x, g.top = px.y - 24 * dp - g.tall;  // it stands over its ring
    }
    // They stay on the glass when their ring has left it, clear of the two buttons and of each other.
    const float room = calm ? 6 * dp : 246 * dp, x0 = env_.left + wide * 0.5f + (save_.swap ? room : 6 * dp), x1 = W - env_.right - wide * 0.5f - (save_.swap ? 6 * dp : room);
    for (Sign& g : sign) g.x = clampv(g.x, x0, x1), g.top = clampv(g.top, env_.top + (calm ? 76.0f : 40.0f) * dp, H - env_.bottom - g.tall - 12 * dp);
    for (int pass = 0; pass < 6; ++pass)
        for (int a = 0; a < 3; ++a)
            for (int b = a + 1; b < 3; ++b) {
                Sign &p = sign[a], &q = sign[b];
                if (p.c < 0 || q.c < 0 || p.top > q.top + q.tall || q.top > p.top + p.tall) continue;
                const float gap = wide * 1.04f - std::fabs(q.x - p.x);
                if (gap <= 0) continue;
                const float way = (q.x != p.x ? q.x > p.x : b > a) ? 0.5f : -0.5f;
                p.x = clampv(p.x - gap * way, x0, x1), q.x = clampv(q.x + gap * way, x0, x1);
            }
    for (int k = 0; k < 3; ++k) {
        const Sign& g = sign[k];
        if (g.c < 0) continue;
        const float x = g.x, s = g.s, sy = g.top + s * 0.5f;
        signs_[0] = maxv(signs_[0], g.top + g.tall), signs_[1] = minv(signs_[1], g.top);
        ui_.shadow(x, sy + 2 * dp, s, s, 7 * dp, 10 * dp, rgba(0x000000, 0.45f * in));
        sleeve(g.c, x, sy, s, time_ * 1.2f + float(k), in);
        if (!g.mash) {
            const sim::CutDef& C = sim::kCut[g.c];
            const int lv = mine().cut[g.c];
            if (C.side < 2) {  // whose it is
                const float bx = x - s * 0.5f, by = sy - s * 0.5f + 3 * dp;
                ui_.box(bx, by, 16 * dp, 16 * dp, 8 * dp, C.side ? rgba(0xf4efe9) : rgba(0x14102a), ink(0.8f), 1.2f * dp);
                ui_.text(C.side ? "B" : "A", bx, by, 7 * dp, kGroove, C.side ? rgba(0x14162e) : rgba(0xffffff));
            }
            for (int m = 0; m < C.max; ++m) {  // how far it goes
                const float mx = x + s * 0.5f + 9 * dp, my = sy + s * 0.5f - (5.0f + 10.0f * float(m)) * dp;
                ui_.box(mx, my, 7 * dp, 7 * dp, 3.5f * dp, m < lv ? ink(1) : (m == lv ? accent(2, 0.55f + 0.45f * std::sin(time_ * 7)) : paper(0.5f)), ink(0.8f), 1.1f * dp);
            }
        }
        float ny = g.top + s + g.name * 1.05f;
        ui_.text(g.title, x, ny, g.name * in, kGroove, g.mash ? gold : ink(1), {kMid, 0.02f, 0, 3.0f * dp, paper(0.85f)});
        ny += g.name * 0.55f + step * 0.85f;
        const TextOpt edge{kMid, 0.04f, 0, 2.6f * dp, paper(0.82f)};
        ny += step * float(words(g.t, x, ny, size, wide, step, ink(0.95f), edge));
        words(g.with, x, ny, size * 0.92f, wide, step, gold, edge);
        if (calm) hot(60 + k, x, g.top + g.tall * 0.5f, wide, g.tall + 40 * dp);  // with the thumbs free, a tap does it too
    }
}

void Game::uiSay() {
    if (!say_[0] || sayT_ > sayHold_ + 0.35f) return;
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f;
    const float in = easeOutBack(sat(sayT_ / 0.20f), 2.2f), out = sat((sayHold_ + 0.35f - sayT_) / 0.35f);
    const float size = (sayHuge_ ? 92.0f : (sayBig_ ? 40.0f : 21.0f)) * dp * (sayHuge_ ? 1.9f - 0.9f * in + 0.10f * sayT_ : 1.5f - 0.5f * in) * (1 + 0.03f * m_.kick), y = sayHuge_ ? H * 0.42f : (sayBig_ ? H * 0.34f : H * 0.235f);
    TextOpt o;
    o.track = 0.03f + 0.03f * sayT_;
    o.glow = glass_ ? 0 : 9 * dp;
    if (sayBig_) o.fade = accent(glass_ ? 0 : 1, out);
    else o.outline = 2.4f * dp, o.edge = paper(0.75f * out);
    ui_.text(say_, cx, y, size, kGroove, ink(out), o);
    if (sub_[0]) ui_.text(sub_, cx, y - size * 0.5f - 15 * dp, 9.5f * dp, kText, ink(0.95f * out), {kMid, 0.30f, 0, 2 * dp, paper(0.6f * out)});
}

// ---- Pause, results, the end ------------------------------------------------------------------------------------------------------------------------

void Game::uiPause() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f;
    ui_.text("THE RECORD WAITS", cx, H * 0.26f, 24 * dp, kGroove, ink(1), {kMid, 0.03f});
    ui_.text(S::song(w_->setup.record + 1).title, cx, H * 0.26f + 32 * dp, 10 * dp, kText, ink(0.8f), {kMid, 0.28f});
    button(20, cx, H * 0.54f, 230 * dp, 56 * dp, "PLAY ON", 17 * dp, 1);
    const float y = H * 0.54f + 74 * dp;
    button(21, cx - 150 * dp, y, 136 * dp, 42 * dp, "START OVER", 10 * dp, 0);
    button(13, cx, y, 136 * dp, 42 * dp, "SETTINGS", 10 * dp, 0);
    button(22, cx + 150 * dp, y, 136 * dp, 42 * dp, "LEAVE", 10 * dp, 0);
    // What the ship carries.
    int n = 0;
    for (int c = 0; c < sim::kCuts; ++c) n += mine().cut[c] > 0;
    for (int m = 0; m < sim::kMashes; ++m) n += mine().has(sim::Mash(m));
    int i = 0;
    const float s = 34 * dp, step = minv(s + 8 * dp, (W - 80 * dp) / float(maxv(n, 1)));
    for (int c = 0; c < sim::kCuts; ++c)
        if (mine().cut[c]) {
            const float x = cx + (float(i++) - float(n - 1) * 0.5f) * step, yy = H - env_.bottom - 44 * dp;
            sleeve(c, x, yy, s, 1, 1);
            for (int k = 0; k < mine().cut[c]; ++k) ui_.box(x + (float(k) - float(mine().cut[c] - 1) * 0.5f) * 8 * dp, yy + s * 0.5f + 8 * dp, 5 * dp, 5 * dp, 2.5f * dp, ink(1));
        }
    for (int m = 0; m < sim::kMashes; ++m)
        if (mine().has(sim::Mash(m))) sleeve(sim::kMashAt + m, cx + (float(i++) - float(n - 1) * 0.5f) * step, H - env_.bottom - 44 * dp, s * 0.95f, 1, 1);
}

void Game::uiResult() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f;
    const sim::Player &q = mine(), &a = atStart_[me_];
    const float in = easeOutCubic(sat(screenT_ / 0.6f));
    ui_.box(cx, H * 0.5f, W, H, 0, paper(0.40f * in));
    const float rx = W * 0.30f, ry = H * 0.40f, r = H * 0.265f * easeOutBack(sat(screenT_ / 0.7f), 1.2f);
    const V4 cc = rgba(kCertCol[cert_]);
    ui_.shadow(rx, ry, r * 2, r * 2, r, 30 * dp, {cc.x, cc.y, cc.z, 0.5f});
    ui_.record(rx, ry, r, time_ * 1.4f, {cc.x * 0.80f, cc.y * 0.80f, cc.z * 0.80f, 1}, accent(0), 0.36f, 0.2f, cert_ == 4 ? 1.0f : 0.45f);
    ui_.text(certName(cert_), rx, ry + r + 24 * dp, 19 * dp, kGroove, cc, {kMid, 0.05f, glass_ ? 0 : 8 * dp, glass_ ? 2 * dp : 0, rgba(0x14162e, 0.8f)});
    char n[48], s[96];
    const float x = W * 0.52f;
    float y = H * 0.17f;
    ui_.text(S::song(w_->setup.record + 1).title, x, y, 19 * dp, kGroove, ink(in), {kLeft, 0.02f});
    y += 40 * dp;
    const i64 got = marked();
    commas(i64(double(got) * double(easeOutCubic(sat((screenT_ - 0.3f) / 1.1f)))), n, sizeof n);
    const float gs = minv(27 * dp, 27 * dp * (W - env_.right - 16 * dp - x) / maxv(ui_.width(n, 27 * dp, kGroove, 0.01f), 1.0f));
    ui_.text(n, x, y, gs, kGroove, accent(glass_ ? 0 : 1), {kLeft, 0.01f});
    y += 38 * dp;
    if (cert_ < 4) {
        commas(certScore(w_->setup.record, maxv(cert_ + 1, 2)), n, sizeof n);
        std::snprintf(s, sizeof s, "%s AT %s", certName(maxv(cert_ + 1, 2)), n);
        ui_.text(s, x, y, 9 * dp, kText, ink(0.75f), {kLeft, 0.14f});
    }
    if (newBest_ && screenT_ > 1.4f) ui_.text("NEW BEST", x + 250 * dp, y, 9 * dp, kText, ink(0.7f + 0.3f * std::sin(time_ * 7)), {kRight, 0.2f});
    y += 26 * dp;
    auto row = [&](const char* k, const char* v) {
        ui_.text(k, x, y, 9.5f * dp, kText, ink(0.75f), {kLeft, 0.12f});
        ui_.text(v, x + 250 * dp, y, 10.5f * dp, kGroove, ink(1), {kRight, 0.02f});
        y += 23 * dp;
    };
    commas(q.kills - a.kills, n, sizeof n), row("SILENCED", n);
    commas(1 + q.chain, n, sizeof n), std::snprintf(s, sizeof s, "X%s", n), row("CHAIN", s);
    const int fl = q.flips - a.flips, mx = q.mixes - a.mixes;
    std::snprintf(s, sizeof s, "%d%%", fl ? mx * 100 / fl : 0), row("FLIPS IN THE MIX", s);
    std::snprintf(s, sizeof s, "%d", q.drops - a.drops), row("BEATS DROPPED", s);
    std::snprintf(s, sizeof s, "%d", q.hits - a.hits), row("HITS TAKEN", s);
    const bool last = w_->setup.record == 9 && mode_ != sim::Mode::After;
    const float by = H - env_.bottom - 44 * dp;
    if (last) ui_.text("THE WHOLE SET. THANK YOU FOR PLAYING.", cx, H * 0.055f + env_.top, 9 * dp, kText, ink(1), {kMid, 0.25f});
    if (two_ && !link_.isHost()) {
        ui_.text(startDue_ ? "HERE IT COMES" : "DJ 1 CHOOSES WHAT COMES NEXT", cx, by, 11 * dp, kText, ink(0.7f + 0.3f * std::sin(time_ * 3)), {kMid, 0.2f});
        button(32, cx - 330 * dp, by, 110 * dp, 42 * dp, "LEAVE", 10 * dp, 0);
        return;
    }
    button(30, cx, by, 236 * dp, 52 * dp, last ? (two_ ? "THE CRATE" : "HOME") : "NEXT RECORD", 14 * dp, 1);
    button(31, cx + 200 * dp, by, 120 * dp, 42 * dp, "AGAIN", 10 * dp, 0);
    if (!last) button(32, cx - 200 * dp, by, 120 * dp, 42 * dp, "HOME", 10 * dp, 0);
}

void Game::uiOver() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f;
    const float in = easeOutCubic(sat(screenT_ / 0.8f));
    ui_.box(cx, H * 0.5f, W, H, 0, paper(0.35f * in));
    ui_.text("THE NEEDLE LIFTS", cx, H * 0.27f, 27 * dp, kGroove, ink(in), {kMid, 0.03f});
    char n[48], s[96];
    commas(total(), n, sizeof n);
    std::snprintf(s, sizeof s, "%s    %d SILENCED", n, mine().kills);
    ui_.text(s, cx, H * 0.27f + 38 * dp, 11 * dp, kText, ink(0.9f * in), {kMid, 0.14f});
    if (two_ && !link_.isHost()) ui_.text(startDue_ ? "HERE IT COMES" : "DJ 1 CAN PLAY IT AGAIN", cx, H * 0.58f, 12 * dp, kText, ink(in), {kMid, 0.2f});
    else button(40, cx, H * 0.58f, 250 * dp, 58 * dp, "PLAY IT AGAIN", 16 * dp, 1);
    button(41, cx, H * 0.58f + 72 * dp, 140 * dp, 42 * dp, "HOME", 10 * dp, 0);
    if (save_.level > 0) ui_.text("TOO MUCH? SETTINGS HAS A CHILL MODE.", cx, H - env_.bottom - 26 * dp, 8.5f * dp, kText, ink(0.65f * in), {kMid, 0.14f});
}

}  // namespace rv
