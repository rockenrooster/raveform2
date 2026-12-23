#pragma once
// One-shots drawn sample by sample at start-up: the drums, the DJ's noises, the crowd.
#include <atomic>
#include <vector>

#include "audio/dsp.h"

namespace rv::snd {

enum Shot : u8 {
    KickDeep, KickHouse, KickHard, KickSub, KickDnb, KickElectro,
    SnareTight, SnareFat, SnareDnb, Clap, ClapBig, Rim,
    HatC, HatD, HatO, Ride, Crash, Shaker, Tamb,
    TomL, TomM, TomH, Conga, Bongo, Clave, Wood, Cowbell, Blip,
    Impact, SubDrop, RevCym, Whoosh, Scratch1, Scratch2, Spinback, NeedleDrop, NeedleLift, Crackle,
    Zap, Pop, PopBig, Thud, Glass, Spark, Hurt, Shield, Charge, Boom, Tick2, Toss, Pickup, Deny,
    CheerS, CheerL, Roar, Hey, Clapping, Whistle,
    kShots
};

int shotNote(int id);  // the pitch class it was drawn on, -1 for what has none

struct Sample {
    std::vector<float> l, r;  // r empty: mono
    int loop = -1;            // where it loops from
};
class Bank {
public:
    void build(int part, int parts);  // parts may be built by threads side by side
    const Sample& operator[](int i) const { return s_[i]; }
    bool ready(int i) const { return done_[i].load(std::memory_order_acquire); }

private:
    Sample s_[kShots];
    std::atomic<bool> done_[kShots] = {};
};

}  // namespace rv::snd
