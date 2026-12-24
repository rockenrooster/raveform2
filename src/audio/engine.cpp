#include "audio/engine.h"

#include <cstdio>
#include <cstdlib>

namespace rv::snd {

namespace {

enum Op : u8 { OpPlay, OpStop, OpLevel, OpSide, OpBuild, OpDropEnd, OpShot, OpSpeed, OpRewind, OpMuffle, OpVolumes, OpCrackle, OpCrowd };

// What a part of each role weighs in the mix before its own trim (decibels). Measured into place by tools/levels.
#include "audio/levels.inc"
#include "audio/tune.inc"
#include "audio/even.inc"

#if defined(RV_DEV)
// For measuring what the ear gets (scripts/who-sings.ps1): with RV_STEMS=<file> every kind of sound goes into its own channel of that file (the ship's
// tune, the other pitched parts, the bass, the drums, the effects: mono floats), and every note
// begun into <file>.txt.
enum Stem { StemTune, StemBand, StemBass, StemDrums, StemFx, kStems };
struct Stems {
    std::FILE *f = nullptr, *t = nullptr;
    float x[kBlock][kStems] = {};
    Stems() {
        if (const char* p = std::getenv("RV_STEMS"); p && *p) {
            char n[400];
            std::snprintf(n, sizeof n, "%s.txt", p);
            f = std::fopen(p, "wb"), t = std::fopen(n, "w");
        }
    }
    ~Stems() { if (f) std::fclose(f); if (t) std::fclose(t); }
    void end() {
        if (f) std::fwrite(x, sizeof x, 1, f);
        std::memset(x, 0, sizeof x);
    }
};
Stems g_stems;
#endif

}  // namespace

float Engine::trimNow(int s, int p) { return partTrim(s, p); }

Engine::~Engine() {
    for (std::thread& t : builders_)
        if (t.joinable()) t.join();
    delete[] pastL_;
    delete[] pastR_;
}

void Engine::init(bool wait) {
    pastL_ = new float[kPast]();
    pastR_ = new float[kPast]();
    for (Line& l : strings_) l.init(2048);
    hall_.init(1.55f, 2.8f, 5200, 160, 24);
    room_.init(0.55f, 0.75f, 7200, 220, 6);
    echo_.init();
    lim_.init();
    for (int i = 0; i < 96; ++i) v_[i].seed = u32(i) * 7919u + 13u;
    for (int i = 0; i < kBuilders; ++i)
        builders_[i] = std::thread([this, i] {
            bank_.build(i, kBuilders);
            built_.fetch_add(1);
        });
    if (wait)
        for (std::thread& t : builders_) t.join();
}

// ---- The game's side ------------------------------------------------------------------------------------------------------

void Engine::play(int s, double from, int lv, int sd) { cmds_.push({OpPlay, s, float(lv), float(sd), 0, 0, from}); }
void Engine::stop(float f) { cmds_.push({OpStop, 0, f}); }
void Engine::level(int lv, double at) { cmds_.push({OpLevel, lv, 0, 0, 0, 0, at}); }
void Engine::side(int s) { cmds_.push({OpSide, s}); }
void Engine::build(double from, double drop) { cmds_.push({OpBuild, 0, float(drop - from), 0, 0, 0, from}); }
void Engine::dropEnds(double at, int lv) { cmds_.push({OpDropEnd, lv, 0, 0, 0, 0, at}); }
void Engine::shot(int id, float g, float pan, float semis, double beat, bool dry) { cmds_.push({OpShot, id, g, pan, semis, dry ? 1.0f : 0.0f, beat}); }
void Engine::speed(float to, float sec) { cmds_.push({OpSpeed, 0, to, sec}); }
void Engine::rewind(float sec, double to) { cmds_.push({OpRewind, 0, sec, 0, 0, 0, to}); }
void Engine::muffle(float hz, float sec) { cmds_.push({OpMuffle, 0, hz, sec}); }
void Engine::volumes(float m, float mu, float fx) { cmds_.push({OpVolumes, 0, m, mu, fx}); }
void Engine::crackle(float g) { cmds_.push({OpCrackle, 0, g}); }
void Engine::crowd(float g) { cmds_.push({OpCrowd, 0, g}); }

Heard Engine::heard(double now, float latency) const {
    Mark m;
    u32 a, b;
    do {
        a = seq_.load(std::memory_order_acquire);
        m = mark_;
        std::atomic_thread_fence(std::memory_order_acquire);
        b = seq_.load(std::memory_order_relaxed);
    } while (a != b || (a & 1));
    Heard h;
    h.playing = m.on;
    h.bpm = m.bps * 60;
    h.speed = m.speed;
    h.beat = m.beat + clampv(now - m.wall - double(latency), -0.4, 0.4) * double(m.bps) * double(m.speed);
    return h;
}

void fft1024(const float* in, float* mag) {
    static float cs[512], sn[512], win[1024];
    static bool made = false;
    if (!made) {
        for (int i = 0; i < 512; ++i) cs[i] = std::cos(kTau * float(i) / 1024), sn[i] = -std::sin(kTau * float(i) / 1024);
        for (int i = 0; i < 1024; ++i) win[i] = 0.5f - 0.5f * std::cos(kTau * float(i) / 1024);
        made = true;
    }
    float re[1024], im[1024];
    for (int i = 0; i < 1024; ++i) {
        int r = 0;
        for (int b = 0; b < 10; ++b) r |= ((i >> b) & 1) << (9 - b);
        re[r] = in[i] * win[i], im[r] = 0;
    }
    for (int n = 2; n <= 1024; n *= 2) {
        const int h = n / 2, st = 1024 / n;
        for (int i = 0; i < 1024; i += n)
            for (int k = 0; k < h; ++k) {
                const float c = cs[k * st], s = sn[k * st];
                const float xr = re[i + k + h] * c - im[i + k + h] * s, xi = re[i + k + h] * s + im[i + k + h] * c;
                re[i + k + h] = re[i + k] - xr, im[i + k + h] = im[i + k] - xi;
                re[i + k] += xr, im[i + k] += xi;
            }
    }
    for (int i = 0; i < 512; ++i) mag[i] = std::sqrt(re[i] * re[i] + im[i] * im[i]) * (1.0f / 256);
}

void Engine::look(float latency, float* wave, float* spec, float& loud) {
    const i64 end = pastAt_.load(std::memory_order_acquire) - i64(latency * kSr * 0.6f);
    float x[1024], mag[512];
    for (int i = 0; i < 1024; ++i) {
        const i64 k = end - 1024 + i;
        x[i] = k >= 0 ? (pastL_[k & (kPast - 1)] + pastR_[k & (kPast - 1)]) * 0.5f : 0;
    }
    for (int i = 0; i < 256; ++i) wave[i] = x[768 + i];
    fft1024(x, mag);
    float e = 0;
    for (float v : x) e += v * v;
    loud = std::sqrt(e / 1024);
    for (int i = 0; i < 64; ++i) {  // bands a sixth of an octave wide, from 40 Hz up, evened out toward the treble
        const float f0 = 40 * std::pow(2.0f, float(i) * 8.7f / 64), f1 = 40 * std::pow(2.0f, float(i + 1) * 8.7f / 64);
        const float a = f0 / (kSr / 1024), b = maxv(f1 / (kSr / 1024), a + 1);
        float m = 0;
        for (int k = maxv(1, int(a)); k < minv(512, int(b) + 1); ++k) m = maxv(m, mag[k]);
        const float db = 6.02f * std::log2(m + 1e-5f) + float(i) * 0.42f;
        spec[i] = sat((db + 44) / 40);
    }
}

// ---- The sound card's side ----------------------------------------------------------------------------------------------------

void Engine::clearVoices() {
    for (Voice& v : v_) v.on = false;
    for (Hit& h : h_) h.s = nullptr;
    dues_ = 0;
}

void Engine::load(int n) {
    song_ = &song(n), songAt_ = n;
    parts_.clear();
    parts_.resize(song_->parts.size());
    for (size_t i = 0; i < parts_.size(); ++i) {
        Track& t = parts_[i];
        t.p = &song_->parts[i];
        auto make = [&](const char* s, std::vector<Step>& st, std::vector<i16>& at) {
            readPattern(s, t.p->read == Read::Drum, st);
            at.assign(size_t(maxv(patternSteps(s), 1)), -1);
            for (size_t k = 0; k < st.size(); ++k) at[size_t(st[k].at)] = i16(k);
        };
        make(t.p->pat, t.steps, t.at);
        make(t.p->pat4 ? t.p->pat4 : t.p->pat, t.steps4, t.at4);
        for (int k = 0; k < 2 && t.p->riff >= 0; ++k) make(t.p->more[k] ? t.p->more[k] : kRiff[t.p->riff].pat[k + 1], t.up[k], t.upAt[k]);
        t.gain = dbGain(kRoleDb[int(t.p->role)] + t.p->db + partTrim(n, int(i)));
        t.cho.init();
    }
    perBlock_ = double(song_->bpm) / 60 * kBlock / double(kSr);
    const float b = 60 / song_->bpm;
    echo_.time(b * 0.75f, b * 0.5f);
    shown_.store(song_);
}

const ChordDef& Engine::chordAt(double beat) const {
    const int n = int(song_->chords.size());
    const i64 bar = i64(std::floor(beat / 4 + 1e-6));
    return song_->chords[size_t(((bar % n) + n) % n)];
}

bool Engine::partOn(const Part& p, int lv) const {
    if (lv == 4) return p.drop && (mashSide < 0 || p.side == 2 || p.side == mashSide);
    return (p.side == 2 || p.side == side_) && lv >= p.lo && lv <= p.hi;
}

void Engine::tell(Role r, int side, int pitch, float vel, float len, double beat) { cues_.push({beat, r, u8(side), u8(clampv(pitch, 0, 127)), vel, len}); }

Voice* Engine::least(int& used) {
    Voice* it = nullptr;
    float worst = -1;
    used = 0;
    for (Voice& v : v_) {
        if (!v.on || v.going) continue;
        ++used;
        const float w = float(v.age) * (v.held ? 0.4f : 2.0f) / (0.05f + v.gNow * 8);  // old, let go of already, faint
        if (w > worst) worst = w, it = &v;
    }
    return it;
}

void Engine::voice(int track, const Patch& p, float midi, float vel, float pan, float seconds, float level) {
    Voice* best = nullptr;
    for (Voice& v : v_)
        if (!v.on) {
            best = &v;
            break;
        }
    int used = 0;
    Voice* gone = least(used);
    if (used >= seats() && gone) gone->hush();  // it makes room without a click
    if (!best) {
        for (Voice& v : v_)
            if (v.going && (!best || v.gNow < best->gNow)) best = &v;
        if (!best) best = &v_[0];
    }
    Line* str = nullptr;
    if (p.kind == Kind::String) str = &strings_[nextString_ = (nextString_ + 1) & 15];
    if (str)
        for (Voice& v : v_)
            if (v.on && v.line == str && v.p && v.p->kind == Kind::String && &v != best) v.on = false;
    float from = -1;
    if (track >= 0) from = parts_[size_t(track)].last, parts_[size_t(track)].last = midi;
#if defined(RV_DEV)
    if (g_stems.t) std::fprintf(g_stems.t, "N %lld %.4f %s %.2f %.3f %.3f\n", (long long)(time_ * double(kSr) + 0.5), beat_, track >= 0 ? parts_[size_t(track)].p->name : "~", double(midi), double(vel), double(seconds));
#endif
    best->start(p, midi, vel, pan, seconds, from, str);
    best->level = level;
    best->part = u8(track >= 0 ? track : 255);
}

void Engine::hit(int track, int id, float vel, float pan, int delay, float semis) {
    if (id < 0 || id >= kShots || !bank_.ready(id)) return;
    Hit* best = nullptr;
    float far_ = -1;
    for (Hit& h : h_) {
        if (!h.s) {
            best = &h;
            break;
        }
        const float w = h.pos / float(h.s->l.size());
        if (w > far_) far_ = w, best = &h;
    }
    const float a = (clampv(pan, -1.0f, 1.0f) + 1) * 0.25f * kPi;
#if defined(RV_DEV)
    if (g_stems.t) std::fprintf(g_stems.t, "X %lld %s %d %.3f %.2f\n", (long long)(time_ * double(kSr) + 0.5) + delay, track >= 0 ? parts_[size_t(track)].p->name : "~", id, double(vel), double(semis));
#endif
    *best = Hit{};
    best->s = &bank_[id];
    best->inc = std::exp2(semis / 12);
    best->gl = std::cos(a) * 1.414f * vel, best->gr = std::sin(a) * 1.414f * vel;
    best->wait = delay;
    best->part = track;
}

void Engine::playStep(int ti, const Step& s, double beat, bool four, float rest) {
    Track& t = parts_[size_t(ti)];
    const Part& p = *t.p;
    const float spb = 60 / song_->bpm;
    const float held = rest > 0 ? rest * spb : (s.len > 1 ? float(s.len) : p.gate) * spb * 0.25f;
    const int off = int(maxv(beat - beat_, 0.0) / perBlock_ * kBlock);
    const float acc = s.vel;
    (void)four;
    t.used = true;
    auto cue = [&](int pitch) { tell(p.role, p.side == 2 ? side_ : p.side, pitch, acc, held, beat); };
    switch (p.read) {
        case Read::Drum: {
            const float hum = 1 + 0.05f * noise(rnd_);
            hit(ti, p.shot, acc * hum, p.pan, off, float(p.oct));
            if (s.kind == 3) hit(ti, p.shot, acc * 0.7f, p.pan, off + int(spb * 0.125f * kSr), float(p.oct));
            if (p.role == Role::Kick && lv_ > 0) {
                const double at = time_ + double(off) / double(kSr);
                const float deep = p.riff >= 0 ? 1.0f : 0.30f + 0.70f * minv(kickNow_, 1.0f);
                kickDeep_ = at - kickAt_ < 0.02 ? maxv(kickDeep_, deep) : deep, kickAt_ = at;
            }
            cue(p.shot);
            break;
        }
        case Read::Scale: {
            const int m = scaleNote(*song_, s.note, s.alter, s.oct + p.oct);
            voice(ti, p.patch, float(m), acc, p.pan, held);
            cue(m);
            break;
        }
        case Read::ChordTone: {
            int n[8];
            const int c = chordNotes(chordAt(beat), song_->key + 3 + 12 * p.oct, p.notes, n);
            const int k = s.note - 1;
            const int m = n[k % c] + 12 * (k / c) + 12 * s.oct + s.alter;
            voice(ti, p.patch, float(m), acc, p.pan, held);
            cue(m);
            break;
        }
        case Read::Root: {
            const ChordDef& c = chordAt(beat);
            int r = (c.bass >= 0 ? c.bass : c.root);
            while (r < 33) r += 12;  // from A1
            const int third = c.n > 1 ? c.iv[1] : 4;
            const int seventh = c.n > 3 && c.iv[3] < 12 ? c.iv[3] : (third == 3 ? 10 : 11);
            const int up[10] = {0, 0, 2, third, 5, 7, 9, seventh, 12, 14};
            const int m = r + up[clampv(int(s.note), 1, 9)] + 12 * (s.oct + p.oct) + s.alter;
            voice(ti, p.patch, float(m), acc, p.pan, held);
            cue(m);
            break;
        }
        case Read::Stab: {
            int n[8];
            const int c = chordNotes(chordAt(beat), song_->key + 3 + 12 * p.oct, p.notes, n);
            for (int i = 0; i < c; ++i) voice(-1, p.patch, float(n[i]), acc, p.pan + (c > 1 ? (float(i) / float(c - 1) - 0.5f) * 0.5f : 0), held);
            for (Voice& v : v_)
                if (v.on && v.part == 255 && v.p == &p.patch) v.part = u8(ti);
            cue(n[c - 1]);
            break;
        }
    }
}

int Engine::under(int midi, double beat, int which) const {
    const ChordDef& c = chordAt(beat);
    for (int m = midi - 3; m > midi - 26; --m)
        for (int i = 0; i < c.n; ++i)
            if (((m - c.root - c.iv[i]) % 12 + 12) % 12 == 0) {
                if (which-- == 0) return m;
                break;
            }
    return midi - 12;
}

// A note of the tune, struck by the ship's instrument; and what the cuts add to it (`rich`: on the eighths only, a phone has other things to play).
void Engine::tuneNote(int ti, int m, double when, float vel, float len, bool rich, bool strong) {
    const int more = gunVoices_.load(std::memory_order_relaxed), deep = gunDeep_.load(std::memory_order_relaxed), wide = wide_.load(std::memory_order_relaxed);
    vel /= std::sqrt(1 + 0.16f * float(more) + (deep ? 0.12f + 0.06f * float(deep) : 0.0f) + 0.05f * float(wide));  // a wider sound, not a louder one
    add({when, ti, 0, 0, vel, 0, len, u8(m), 0, u8(strong ? 2 : 1)});
    if (!rich) return;
    for (int h = 0; h < more; ++h) add({when, ti, 0, 0, 0.44f * vel, 0, len, u8(h == 2 ? m + 12 : under(m, when, h))});  // HARMONY: the chord's notes below it, then the octave
    if (deep) add({when, ti, 0, 0, (0.32f + 0.10f * float(deep)) * vel, 0, len, u8(m - 12)});
    for (int k = 0; wide && k < 2; ++k) add({when + 0.02 + 0.015 * k, ti, 0, 0, (0.24f + 0.08f * float(wide)) * vel, 0, len, u8(m), i8(k ? 9 : -9)});  // STEREO: once more on either side, a hair apart
}

// Every shot is the tune's next note (the first game's rule): the one that stands on its sixteenth, at full voice; two or three shots within one
// sixteenth play it again in the next octave. In a drop side B's instrument has the same tune an octave below, and a wide one joins, both on the eighths.
void Engine::shoot(int ti, double b, int shots, float swing) {
    const Part& p = *parts_[size_t(ti)].p;
    const bool second = lv_ == 4 && p.side != 0;
    const int notes = shots > 8 ? shots / 2 : shots;  // (nobody hears more than eight a beat as notes, and they are dear)
    for (i64 k = i64(std::ceil(b * notes - 1e-6)); double(k) < (b + 0.25) * notes - 1e-6; ++k) {
        const TuneAt t = tuneAt(k, notes);
        const bool eighth = (t.step & 1) == 0 && !t.again, strong = song_->strong[t.step] && !t.again;
        if (second && !eighth) continue;
        const double at = double(k) / notes;
        const bool grid = at * 4 - std::floor(at * 4 + 1e-6) < 1e-3;
        const float vel = strong ? 1.0f : (t.again ? 0.50f : (eighth ? 0.80f : 0.68f));
        const float len = clampv(2.6f / float(notes), 0.45f, 1.1f) * (1 + 0.5f * float(gunLong_.load(std::memory_order_relaxed)));  // two or three sound into each other
        tuneNote(ti, (t.again ? tuneAgain(song_->line[t.step]) : int(song_->line[t.step])) - (second && p.side == 1 ? 12 : 0), at + (grid && (t.step & 1) ? double(swing) : 0.0), second ? 0.7f * vel : vel, len, eighth && !second, strong);
    }
}

void Engine::sixteenth(i64 n) {
    const double b = double(n) / 4;
    // Changes of intensity land on their beat.
    if (lvNext_ >= 0 && b >= lvAt_ - 1e-6) {
        if (lvNext_ > lv_ && lvNext_ > 1) hit(-1, Crash, 0.42f, 0.1f, 0, 0);
        lv_ = lvNext_, lvNext_ = -1;
    }
    if (dropAt_ >= 0 && b >= dropAt_ - 1e-6) {
        lv_ = 4;
        lvNext_ = -1;
        dropAt_ = buildFrom_ = -1;
        hit(-1, Impact, 1.0f, 0, 0, 0);
        hit(-1, Crash, 0.60f, -0.2f, 0, 0);
        hit(-1, Roar, 0.62f, 0, 2400, 0);
        tell(Role::Fx, 0, 4, 1, 1, b);
    }
    if (dropEnd_ >= 0 && b >= dropEnd_ - 1e-6) {
        lv_ = lvAfter_;
        dropEnd_ = -1;
        hit(-1, Crash, 0.45f, 0.2f, 0, 0);
        hit(-1, CheerL, 0.40f, 0, 4800, 0);
    }
    const bool building = buildFrom_ >= 0 && b >= buildFrom_ - 1e-6 && dropAt_ > 0;
    if (building) {
        // The roll: eighths, sixteenths, then twice that; the last beat hangs in the air.
        const double left = dropAt_ - b, all = dropAt_ - buildFrom_;
        const float u = float(1 - left / maxv(all, 0.25));
        if (left > 1.01) {
            const bool on = left > 2.6 ? (n & 1) == 0 : true;
            if (on) hit(-1, SnareTight, 0.16f + 0.42f * u, 0.15f, 0, -2 + 7 * u);
            if (left <= 2.1) hit(-1, SnareTight, 0.12f + 0.34f * u, -0.15f, int(kSr * 60 / song_->bpm / 8), -1 + 7 * u);
            if ((n & 3) == 0) hit(-1, ClapBig, 0.30f + 0.25f * u, 0, 0, 0), tell(Role::Snare, side_, 0, 0.7f + 0.5f * u, 0.1f, b);
        } else if (std::fabs(left - 1) < 0.01) {
            hit(-1, RevCym, 0.75f, 0, 0, 3);
            hit(-1, Hey, 0.75f, 0, 0, 0);
        }
    }
    // A fill before the band steps up.
    const bool fill = !building && lvNext_ > lv_ && lvNext_ > 1 && lvAt_ - b <= 1.01 && lvAt_ - b > 0.01;
    if (fill) hit(-1, (n & 1) ? SnareTight : TomM, 0.20f + 0.10f * float(4 - (lvAt_ - b) * 4), (n & 1) ? 0.3f : -0.3f, 0, float(n & 3) * 1.5f);

    const float sw = song_->swing * 0.25f * float(n & 1), swing = song_->swing * 0.25f;
    const bool gunOn = gun_.load(std::memory_order_relaxed), own = byShots_.load(std::memory_order_relaxed);
    const int shots = clampv(gunSteps_.load(std::memory_order_relaxed), 1, 16);
    for (int i = 0; i < int(parts_.size()); ++i) {
        Track& t = parts_[size_t(i)];
        const Part& p = *t.p;
        if (solo >= 0 && solo != i) continue;
        const bool four = lv_ == 4;
        const auto& at = four ? t.at4 : t.at;
        const auto& st = four ? t.steps4 : t.steps;
        const int k = int(((n % i64(at.size())) + i64(at.size())) % i64(at.size()));
        if (p.role == Role::Gun) {  // the ship's own instrument: it plays while the ship fires
            if (lv_ == 4 ? !p.drop : p.side != side_) continue;
            const int step = int(((n % kTune) + kTune) % kTune);
            if (gunOn) shoot(i, b, shots, swing);
            else if (lv_ == 0 && n % 16 % 6 == 0 && n % 16 < 13) tuneNote(i, song_->line[step], b, 0.5f, 1.6f, false, false);  // a calm remembers it: three notes a bar
            else if (!own && lv_ > 0 && !(building && dropAt_ - b <= 1.01)) shoot(i, b, shots, swing);  // nobody there to play it: the menus (at the pace of the ship behind them), LISTEN
            continue;
        }
        if (p.riff >= 0) {  // the player's band: as long as the ship carries the cut
            const int l = riff_[p.riff].load(std::memory_order_relaxed), had = riffHad_[p.riff];
            if (l != had) riffFrom_[p.riff] = had >= 0 && l > had ? b : -99, riffHad_[p.riff] = l;
            if (l <= 0 || (lv_ == 4 ? !p.drop : p.side != 2 && p.side != side_)) continue;  // (also in a break: there it stands alone over the chords)
            if (building && dropAt_ - b <= 1.01) continue;
            const auto& ra = l == 1 ? t.at : t.upAt[minv(l, 3) - 2];
            const int rs = ra[size_t(((n % i64(ra.size())) + i64(ra.size())) % i64(ra.size()))];
            const float fresh = 1 + 1.2f * sat(1 - float(b - riffFrom_[p.riff]) / 8);  // a new one steps forward for two bars
            if (rs >= 0 && l >= 4 && dues_ < 256) due_[dues_++] = {b + double(sw) + (p.read == Read::Drum ? 0.75 : 0.0), i, rs, 3, 0.45f, i8(p.read == Read::Drum ? 0 : 1)};  // a mashup's: doubled an octave up, a drum answered
            if (rs >= 0 && dues_ < 256) due_[dues_++] = {b + double(sw), i, rs, u8(l == 1 ? 0 : minv(l, 3)), fresh};
            continue;
        }
        const int si = at[size_t(k)];
        if (si < 0) continue;
        const Step& s = st[size_t(si)];
        if (s.len > 2) t.heldFrom = b, t.heldTo = b + double(s.len) / 4, t.heldStep = si;
        if (!partOn(p, lv_)) continue;
        if (building && (p.role == Role::Kick || p.role == Role::Bass) && dropAt_ - b <= maxv(1.0, (dropAt_ - buildFrom_) * 0.5)) continue;
        if (building && dropAt_ - b <= 1.01 && p.role != Role::Pad) continue;
        if (fill && (p.role == Role::Kick)) continue;
        if (dues_ < 256) due_[dues_++] = {b + double(sw), i, si, u8(four)};
    }
    if ((n & 3) == 0) tell(Role::Fx, side_, 0, 1, 0, b);  // the beat itself
}

void Engine::run(const Cmd& c) {
    switch (c.op) {
        case OpPlay:
            clearVoices();
            load(c.i);
            beat_ = c.t;
            last16_ = i64(std::floor(c.t * 4 - 1e-6));
            lv_ = int(c.a), side_ = int(c.b);
            lvNext_ = -1, dropAt_ = buildFrom_ = dropEnd_ = -1;
            rolling_ = true;
            fade_ = 1, fadeStep_ = 0;
            for (int& had : riffHad_) had = -1;
            for (int s = 0; s < 2; ++s) {
                const float g = s == side_ || lv_ == 4 ? 1.0f : 0.0f, all[3] = {g, g, g};
                iso_[s].set(all);
            }
            break;
        case OpStop: fadeStep_ = -float(kBlock) / (maxv(c.a, 0.01f) * kSr); break;
        case OpLevel: lvNext_ = c.i, lvAt_ = c.t; break;
        case OpSide: {
            if (side_ == c.i) break;
            side_ = c.i;
            if (!song_ || lv_ == 4) break;
            for (int i = 0; i < int(parts_.size()); ++i) {  // long notes already begun on that side come in with it
                Track& t = parts_[size_t(i)];
                if (solo >= 0 && solo != i) continue;
                if (t.p->side != side_ || !partOn(*t.p, lv_) || t.p->read == Read::Drum || t.p->role == Role::Gun) continue;
                if (t.heldStep >= 0 && beat_ > t.heldFrom + 0.02 && t.heldTo - beat_ > 0.3) playStep(i, t.steps[size_t(t.heldStep)], beat_, false, float(t.heldTo - beat_));
            }
            break;
        }
        case OpBuild: buildFrom_ = c.t, dropAt_ = c.t + double(c.a); break;
        case OpDropEnd: dropEnd_ = c.t, lvAfter_ = c.i; break;
        case OpShot: {
            // What has a note of its own is moved to the song's key, the short way round.
            float key = 0;
            if (const int note = shotNote(c.i); note >= 0 && song_) {
                const int d = ((song_->key - note) % 12 + 12) % 12;
                key = float(d > 6 ? d - 12 : d);
            }
            hit(-1, c.i, c.a * volFx_, c.b, c.t > beat_ ? int((c.t - beat_) / perBlock_ * kBlock) : 0, c.c + key);
            break;
        }
        case OpSpeed:
            speedTo_ = c.a;
            speedStep_ = c.b > 0.001f ? std::fabs(speedTo_ - speed_) / (c.b * kSr) : 10;
            break;
        case OpRewind:
            rewinding_ = rewindLen_ = int(c.a * kSr);
            rewindPos_ = double(pastAt_.load());
            rewindTo_ = c.t;
            break;
        case OpMuffle: muffleTo_ = c.a, muffleRate_ = maxv(c.b, 0.01f); break;
        case OpVolumes: volM_ = c.a, volMu_ = c.b, volFx_ = c.c; break;
        case OpCrackle: crackleTo_ = c.a; break;
        case OpCrowd: bedTo_ = c.a; break;
        default: break;
    }
}

void Engine::census(char* out, size_t n) const {
    size_t at = size_t(std::snprintf(out, n, "%d voices (room for %d at the least), %.0f%% of them too faint to hear:", most_, lowest_, double(faint_) * 100));
    for (int i = 0; i < 48; ++i)
        if (mostBy_[i] > 1 && at + 40 < n) at += size_t(std::snprintf(out + at, n - at, " %s %d,", i < int(parts_.size()) ? parts_[size_t(i)].p->name : "?", int(mostBy_[i])));
}

void Engine::block(St& out) {
    out.clear();
    St side[2], shared, fx, sHall, sRoom, sEcho;
    side[0].clear(), side[1].clear(), shared.clear(), fx.clear(), sHall.clear(), sRoom.clear(), sEcho.clear();
    if (rolling_ && song_) {
        const double end = beat_ + perBlock_;
        i64 n = last16_;
        while (double(n + 1) / 4 < end) sixteenth(++n);
        last16_ = n;
        for (int i = 0; i < dues_;) {
            if (due_[i].beat < end) {
                const Due d = due_[i];
                due_[i] = due_[--dues_];
                Track& t = parts_[size_t(d.track)];
                if (d.midi) {
                    t.used = true;
                    const float sec = (d.len > 0 ? d.len : t.p->gate * 0.25f) * 60 / song_->bpm;
                    voice(d.track, t.p->patch, float(d.midi), d.vel, clampv(t.p->pan + 0.1f * float(d.pan), -1.0f, 1.0f), sec, dbGain(evenDb(songAt_, t.p->side, d.midi)));
                    if (d.sung && (lv_ != 4 || t.p->side == 0)) tell(Role::Lead, lv_ == 4 ? side_ : t.p->side, d.midi, d.sung == 2 ? 1.0f : 0.5f, sec, d.beat);  // (what it is to the melody, not how loud: the lights go by it)
                } else {
                    Step st = (d.from >= 2 ? t.up[d.from - 2] : (d.from ? t.steps4 : t.steps))[size_t(d.step)];
                    st.vel *= d.vel, st.oct = i8(st.oct + d.oct);
                    playStep(d.track, st, d.beat, d.from == 1, d.len);
                }
            } else {
                ++i;
            }
        }
    }
    for (Track& t : parts_) t.buf.clear();
    if (int used = 0; live_.load(std::memory_order_relaxed) && seats() < kSeats)  // the room has shrunk: the least of them go
        for (int k = 0; k < 3; ++k)
            if (Voice* v = least(used); v && used > seats()) v->hush();
    // Voices into their parts.
    const float gunCut = gunCut_;
    for (Voice& v : v_) {
        if (!v.on) continue;
        if (v.part >= parts_.size()) {
            v.on = false;
            continue;
        }
        St& b = parts_[v.part].buf;
        v.run(b.l, b.r, beat_, parts_[v.part].p->role == Role::Gun ? gunCut : 1.0f, 0);
    }
#if defined(RV_DEV)
    int sounding = 0, faint = 0;
    for (const Voice& v : v_) sounding += v.on, faint += v.on && v.gNow < 0.002f && v.age > 20;
    if (sounding > most_) {
        most_ = sounding, faint_ = float(faint) / float(maxv(sounding, 1));
        for (u8& c : mostBy_) c = 0;
        for (const Voice& v : v_)
            if (v.on) ++mostBy_[v.part < parts_.size() ? minv(int(v.part), 46) : 47];
    }
#endif
    for (Hit& h : h_) {
        if (!h.s) continue;
        St& b = h.part >= 0 && h.part < int(parts_.size()) ? parts_[size_t(h.part)].buf : fx;
        const Sample& s = *h.s;
        const int n = int(s.l.size());
        const float *L = s.l.data(), *R = s.r.empty() ? L : s.r.data();
        int i = 0;
        if (h.wait >= kBlock) {
            h.wait -= kBlock;
            continue;
        }
        i = h.wait, h.wait = 0;
        for (; i < kBlock; ++i) {
            const int k = int(h.pos);
            if (k + 1 >= n) {
                h.s = nullptr;
                break;
            }
            const float f = h.pos - float(k);
            b.l[i] += (L[k] + (L[k + 1] - L[k]) * f) * h.gl;
            b.r[i] += (R[k] + (R[k + 1] - R[k]) * f) * h.gr;
            h.pos += h.inc;
        }
    }
    // The kick pushes the others down; they swing back within the beat.
    const float spb = song_ ? 60 / song_->bpm : 0.5f;
    const float since = float(time_ - kickAt_) / (spb * 0.72f);
    const float dip = (since < 0 || since > 1 ? 0 : (1 - since) * (1 - since) * minv(since * 40, 1.0f)) * kickDeep_;
    // The song's own kick is a hint in play (a little more of one in a drop): the big one comes with SIDECHAIN. Its other low drums stand back too.
    const bool own = byShots_.load(std::memory_order_relaxed);
    const int eaten = eaten_.load(std::memory_order_relaxed);
    for (int k = 0; k < 4; ++k) left_[k] += (((eaten >> k) & 1 ? 0.03f : 1.0f) - left_[k]) * 0.004f;
    const bool sings = !own || gun_.load(std::memory_order_relaxed);
    sing_ += ((sings ? 1.0f : 0.0f) - sing_) * (sings ? 0.010f : 0.0008f);  // while the ship plays the chords step back behind its tune (a second after it stops they are there again)
    kickNow_ += ((own ? (lv_ == 4 ? 0.50f : 0.25f) : 1.0f) - kickNow_) * 0.006f;
    for (Track& t : parts_) {
        const Part& p = *t.p;
        if (!t.used) continue;
        if (p.chorus > 0) t.cho.run(t.buf, p.chorus);
        float g = t.gain * (1 - p.duck * dip) * volMu_ * fade_;
        if (p.riff < 0) g *= p.role == Role::Bass ? left_[1] : (p.role == Role::Chord ? left_[2] : (p.role == Role::Pad ? left_[3] : (p.read == Read::Drum ? left_[0] : 1.0f)));
        if (p.role == Role::Chord || p.role == Role::Pad || p.role == Role::Arp) g *= 1 - (raw ? 0.0f : 0.29f) * sing_;
        if (p.role == Role::Gun && !raw) g *= dbGain(kTuneDb[songAt_][lv_ == 4 ? 2 : p.side & 1]);
        if (p.riff < 0 && p.role == Role::Bass) g *= 1 + 0.60f * (1 - kickNow_);  // where the drum stands back the bass line carries the bottom
        if (p.riff < 0 && p.role == Role::Kick) g *= kickNow_;
        else if (p.riff < 0 && p.role == Role::Perc && p.shot >= TomL && p.shot <= TomH) g *= 0.35f + 0.65f * kickNow_;
        if (lv_ == 4 && (p.role == Role::Kick || p.role == Role::Bass)) g *= 1.22f;  // two bands at once stand on a wider floor
        St& bus = p.side == 2 || p.role == Role::Gun ? shared : side[p.side];
        const float echo = 1 + (p.role == Role::Gun ? 0.5f : 0.0f) * float(gunEcho_.load(std::memory_order_relaxed));
#if defined(RV_DEV)
        if (g_stems.f) {
            const int k = p.role == Role::Gun ? StemTune : (p.role == Role::Bass ? StemBass : (p.read == Read::Drum ? StemDrums : StemBand));
            for (int i = 0; i < kBlock; ++i) g_stems.x[i][k] += (t.buf.l[i] + t.buf.r[i]) * 0.5f * g * lift_;
        }
#endif
        for (int i = 0; i < kBlock; ++i) {
            const float l = t.buf.l[i] * g, r = t.buf.r[i] * g;
            bus.l[i] += l, bus.r[i] += r;
            sHall.l[i] += l * p.hall, sHall.r[i] += r * p.hall;
            sRoom.l[i] += l * p.room, sRoom.r[i] += r * p.room;
            sEcho.l[i] += l * p.echo * echo, sEcho.r[i] += r * p.echo * echo;
        }
    }
    // Each side as clear as the other, and a little clearer while few play.
    for (int s = 0; s < 2; ++s) {
        clear_[s] += (kPresence[clampv(songAt_, 0, 10)][s] + (lv_ <= 2 ? 1.5f : 0.0f) - clear_[s]) * 0.01f;
        clearLo_[s].set(2500, clear_[s] * 1.3f), clearHi_[s].set(7500, clear_[s] * -1.5f);
        for (int i = 0; i < kBlock && !raw; ++i) {
            const f4 x = clearHi_[s].highs(clearLo_[s].highs(f4{side[s].l[i], side[s].r[i], 0, 0}));
            side[s].l[i] = x[0], side[s].r[i] = x[1];
        }
    }
    // Which side is on the speakers. Highs change over at once, then the middle, the bass last and fast.
    for (int s = 0; s < 2; ++s) {
        const float g = lv_ == 4 || s == side_ ? 1.0f : 0.0f;
        const float to[3] = {g, g, g};
        iso_[s].run(side[s], to, s == side_ ? 28 : 60);
    }
    echo_.run(sEcho, sHall);  // the echo rings on in the hall
    St wet;
    wet.clear();
    hall_.run(sHall, wet);
    room_.run(sRoom, wet);
    if (raw) wet.clear();
    // The build: a rising noise and a filter that lifts the floor away.
    const bool building = buildFrom_ >= 0 && beat_ >= buildFrom_ && dropAt_ > 0;
    const float u = building ? sat(float((beat_ - buildFrom_) / maxv(dropAt_ - buildFrom_, 0.25))) : 0;
    const float sweepTo = building ? 30 + 420 * u * u : 20;
    sweep_ += (sweepTo - sweep_) * (building ? 0.02f : 0.5f);
    riser_ += ((building && dropAt_ - beat_ > 0.06 ? 0.03f + 0.16f * u * u : 0) - riser_) * 0.05f;
    hp_[0].set(sweep_, 0.05f), hp_[1].set(sweep_, 0.05f);
    const bool lifted = sweep_ > 24;
    if (riser_ > 1e-4f) riserF_.set(500 + 7500 * u * u, 0.62f);
    muffle_ += (muffleTo_ - muffle_) * (1 - std::exp(-float(kBlock) * kInvSr / (muffleRate_ * 0.3f)));
    const bool dull = muffle_ < 17000;
    if (dull) master_[0].set(muffle_, 0.25f), master_[1].set(muffle_, 0.1f);
    crackle_ += (crackleTo_ - crackle_) * 0.002f, bed_ += (bedTo_ - bed_) * 0.0012f;
    const Sample &ck = bank_[Crackle], &rm = bank_[CheerL];
    const bool ckOn = crackle_ > 1e-4f && bank_.ready(Crackle), rmOn = bed_ > 1e-4f && bank_.ready(CheerL);
    riserPh_ += float(kBlock) * kInvSr * (180 + 900 * u * u);
    lift_ += ((lv_ == 4 ? 1.26f : 1.0f) - lift_) * 0.03f;
    fxTop_.set(6500, -4.5f);  // what bursts and breaks is made of noise: less of its top
    for (int i = 0; i < kBlock; ++i) {
        f4 x{side[0].l[i] + side[1].l[i] + shared.l[i] + wet.l[i], side[0].r[i] + side[1].r[i] + shared.r[i] + wet.r[i], 0, 0};
        x *= lift_;
        if (riser_ > 1e-4f) x += riserF_.band(f4{noise(rnd_), noise(rnd_), 0, 0}) * riser_ * volMu_;
        if (lifted) x = hp_[1].high(hp_[0].high(x));
        if (dull) x = master_[1].low(master_[0].low(x));
        x += fxTop_.highs(f4{fx.l[i], fx.r[i], 0, 0}) * 0.62f;
#if defined(RV_DEV)
        g_stems.x[i][StemFx] += (fx.l[i] + fx.r[i]) * 0.31f;
#endif
        if (ckOn) {
            const int n = int(ck.l.size()), k = int(crackPos_);
            x += f4{ck.l[size_t(k)], ck.r[size_t(k)], 0, 0} * crackle_;
            crackPos_ = float(k + 1 >= n ? 0 : k + 1);
        }
        if (rmOn) {  // the crowd's murmur: a cheer slowed to a third, twice over
            const int n = int(rm.l.size()) - 2;
            bedPos_ += 0.34f;
            if (bedPos_ >= float(n)) bedPos_ -= float(n);
            const float q = bedPos_ + float(n) * 0.5f >= float(n) ? bedPos_ - float(n) * 0.5f : bedPos_ + float(n) * 0.5f;
            const float w = std::fabs(bedPos_ / float(n) * 2 - 1);
            const size_t a = size_t(bedPos_), b = size_t(q);
            x += f4{rm.l[a] * (1 - w) + rm.r[b] * w, rm.r[a] * (1 - w) + rm.l[b] * w, 0, 0} * bed_;
        }
        out.l[i] = x[0], out.r[i] = x[1];
    }
#if defined(RV_DEV)
    g_stems.end();
#endif
    fade_ = clampv(fade_ + fadeStep_, 0.0f, 1.0f);
    if (fade_ <= 0 && fadeStep_ < 0) rolling_ = false, fadeStep_ = 0;
    if (rolling_) beat_ += perBlock_;
    time_ += double(kBlock) / double(kSr);
}

// One block of what leaves the speaker: the platter, then the desk.
void Engine::master() {
    i64 past = pastAt_.load(std::memory_order_relaxed);
    St b;
    for (int i = 0; i < kBlock; ++i) {
        if (rewinding_ > 0) {  // the record is dragged back under the needle
            const float u = 1 - float(rewinding_) / float(rewindLen_);
            const float rate = u < 0.12f ? lerp(1.0f, -2.6f, u / 0.12f) : (u < 0.80f ? -2.6f - 0.8f * std::sin((u - 0.12f) * 9) : lerp(-2.6f, 0.0f, (u - 0.80f) / 0.20f));
            rewindPos_ += double(rate);
            const i64 k = i64(rewindPos_);
            const float f = float(rewindPos_ - double(k));
            const i64 m = kPast - 1;
            b.l[i] = pastL_[k & m] * (1 - f) + pastL_[(k + 1) & m] * f, b.r[i] = pastR_[k & m] * (1 - f) + pastR_[(k + 1) & m] * f;
            if (--rewinding_ == 0) {
                clearVoices();
                hall_.clear(), room_.clear(), echo_.clear();
                beat_ = rewindTo_;
                last16_ = i64(std::floor(beat_ * 4 - 1e-6));
                lvNext_ = -1, dropAt_ = buildFrom_ = -1;
                if (lv_ == 4) lv_ = 3, dropEnd_ = -1;
                speed_ = 0.05f, speedTo_ = 1, speedStep_ = 1 / (0.30f * kSr);
                read_ = double(made_);
            }
            continue;
        }
        speed_ = speedTo_ > speed_ ? minv(speedTo_, speed_ + speedStep_) : maxv(speedTo_, speed_ - speedStep_);
        while (made_ < i64(read_) + 3) {
            St x;
            block(x);
            for (int k = 0; k < kBlock; ++k) pl_[(made_ + k) & (kPlat - 1)] = x.l[k], pr_[(made_ + k) & (kPlat - 1)] = x.r[k];
            made_ += kBlock;
        }
        const i64 k = i64(read_);
        const float f = float(read_ - double(k));
        if (f < 1e-6f) {
            b.l[i] = pl_[k & (kPlat - 1)], b.r[i] = pr_[k & (kPlat - 1)];
        } else {
            auto cub = [&](const float* q) {
                const float a0 = q[(k - 1) & (kPlat - 1)], a1 = q[k & (kPlat - 1)], a2 = q[(k + 1) & (kPlat - 1)], a3 = q[(k + 2) & (kPlat - 1)];
                return a1 + 0.5f * f * (a2 - a0 + f * (2 * a0 - 5 * a1 + 4 * a2 - a3 + f * (3 * (a1 - a2) + a3 - a0)));
            };
            b.l[i] = cub(pl_), b.r[i] = cub(pr_);
        }
        read_ += double(speed_);
    }
    if (raw) {
        for (int i = 0; i < kBlock; ++i) out_[2 * i] = b.l[i], out_[2 * i + 1] = b.r[i];
        return;
    }
    // The desk: glue, a little heat, the ceiling.
    dc_.hz(30);
    glue_.run(b, -17, 2.0f, 14, 150, 0);
    exLow_.set(115, 0.2f), exBand_.set(260, 0.12f);
    air_.set(2800, 6.5f), shine_.set(8000, -6.0f), top_.set(16500, 0.30f);  // clear, but no hiss: nothing much lives above 16 kHz
    for (int i = 0; i < kBlock; ++i) {
        f4 x = dc_.high(f4{b.l[i], b.r[i], 0, 0});
        // What a small speaker cannot play it can suggest: the bass's own overtones, added back above it.
        const f4 low = exLow_.low(set1((x[0] + x[1]) * 0.5f));
        const f4 over = exBand_.band(softClip(low * 6.0f) - low * 1.2f);
        x += over * 0.11f;
        x = top_.low(shine_.highs(air_.highs(x)));
        x = softClip(x * (kMasterGain * 0.62f)) * (1.34f * volM_);
        b.l[i] = x[0], b.r[i] = x[1];
    }
    lim_.run(b, 0.95f);
    for (int i = 0; i < kBlock; ++i) {
        out_[2 * i] = b.l[i], out_[2 * i + 1] = b.r[i];
        if (rewinding_ <= 0) pastL_[past & (kPast - 1)] = b.l[i], pastR_[past & (kPast - 1)] = b.r[i], ++past;
    }
    pastAt_.store(past, std::memory_order_release);
}

void Engine::mix(float* o, int frames) {
    const double t0 = nowSeconds();
    while (const Cmd* c = cmds_.peek()) {
        run(*c);
        cmds_.pop();
    }
    {  // where this buffer begins, told to the picture
        seq_.fetch_add(1, std::memory_order_acq_rel);
        mark_.wall = t0;
        mark_.beat = beat_ - (double(made_ - i64(read_)) + double(kBlock - outAt_) * double(speed_)) / kBlock * perBlock_;
        mark_.bps = song_ ? song_->bpm / 60 : 2;
        mark_.speed = rewinding_ > 0 ? 0.0f : speed_;
        mark_.on = rolling_;
        seq_.fetch_add(1, std::memory_order_release);
    }
    // Whole blocks only, handed out in whatever pieces the phone asks for. (Once the last piece of a request was cut short and the filters,
    // the compressor and the limiter were fed silence for the rest: on a phone that asks for 240, sixteen dead samples 200 times a second.)
    for (int done = 0; done < frames;) {
        if (outAt_ >= kBlock) master(), outAt_ = 0;
        const int n = minv(kBlock - outAt_, frames - done);
        std::memcpy(o + 2 * done, out_ + 2 * outAt_, size_t(n) * 2 * sizeof(float));
        done += n, outAt_ += n;
    }
    const float ms = float(nowSeconds() - t0) * 1000, share = ms / (float(frames) / kSr * 1000);
    load_.store(load_.load() * 0.98f + share * 0.02f);
    worst_.store(maxv(worst_.load() * 0.9995f, share));
    if (!live_.load(std::memory_order_relaxed)) return;
    if (share > 0.75f) seats_ = maxv(seats() - 6, 44), easy_ = 0, lowest_ = minv(lowest_, seats());
    else if (share < 0.55f && (easy_ += frames) > kSr) seats_ = minv(seats() + 3, kSeats), easy_ = 0;
}

}  // namespace rv::snd
