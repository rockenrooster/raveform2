#pragma once
// The rack: a hall and a room, an echo that crosses the stereo field, a chorus, the DJ's isolator, glue and a limiter.
#include "audio/dsp.h"

namespace rv::snd {

struct St { float l[kBlock], r[kBlock]; void clear() { std::memset(this, 0, sizeof *this); } };

// Eight lines in two vectors, mixed through a Hadamard matrix, each slowly wandering; the input is smeared by four allpasses.
class Reverb {
public:
    void init(float size, float seconds, float dampHz, float lowHz, float preMs);
    void run(const St& in, St& out);  // out is added to
    void clear();
private:
    Line d_[8], ap_[4], pre_[2];
    float len_[8], fb_[8], wob_[8];
    f4 lp_[2]{}, hp_[2]{};
    float cl_ = 0.3f, ch_ = 0.01f, preLen_ = 0;
};

class Echo {
public:
    void init() { a_.init(int(kSr * 2)), b_.init(int(kSr * 2)); }
    void time(float leftSec, float rightSec) { tl_ = minv(leftSec, 1.9f) * kSr, tr_ = minv(rightSec, 1.9f) * kSr; }
    float feedback = 0.42f;
    void run(const St& in, St& out);
    void clear() { a_.clear(), b_.clear(); }
private:
    Line a_, b_;
    float tl_ = 12000, tr_ = 12000, nl_ = 12000, nr_ = 12000;
    Pole lp_, hp_;
};

class Chorus {
public:
    void init() { a_.init(2048), b_.init(2048); }
    void run(St& x, float depth);  // depth 0..1 mixes and widens
private:
    Line a_, b_;
    float ph_ = 0;
};

// Three bands with steep edges (180 Hz, 2.6 kHz) and a gain on each: how a DJ swaps two basses.
class Isolator {
public:
    Isolator();
    void run(St& x, const float to[3], float ms);  // gains glide to `to` in about ms
    void set(const float g[3]) { for (int i = 0; i < 3; ++i) g_[i] = g[i]; }
private:
    Svf l_[2], h_[2], m_[2], t_[2];
    float g_[3] = {1, 1, 1};
};

class Glue {  // a slow compressor over everything
public:
    void run(St& x, float threshDb, float ratio, float attackMs, float releaseMs, float makeDb);
    float reduction() const { return env_; }
private:
    float env_ = 0;
    Pole key_;
};

class Limiter {  // looks 2 ms ahead, never lets a peak past the ceiling
public:
    void init() { a_.init(256), b_.init(256); }
    void run(St& x, float ceiling);
    float least = 1;
private:
    static constexpr int kLook = 96;
    Line a_, b_;
    float g_ = 1, hold_[kLook]{};
    int at_ = 0;
};

}  // namespace rv::snd
