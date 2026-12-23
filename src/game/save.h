#pragma once
#include "core/base.h"
namespace rv {
struct Save {
    // Settings.
    int music = 80, effects = 85, haptics = 1, quality = -1, calm = 0, level = 1, swap = 0;
    int autoTier = -1;           // what "auto" has settled on here
    int noMsaa = 0;              // a start with smoothed edges died here: never again
    int delay = 0;               // milliseconds the sound comes later than measured (some Bluetooth speakers)
    // What has been done.
    int reached = 2;             // the last record that may be chosen (0..9)
    i64 best[10] = {};
    i64 kit[10] = {};            // the cuts a set had when it first came to each record: two bits a cut
    int cert[10] = {};           // 0 none, 1 silver, 2 gold, 3 platinum, 4 diamond
    i64 bestSet = 0;
    int bestStage = 0;           // afterhours
    int plays = 0, flips = 0, mixes = 0, drops = 0, kills = 0;
    int taught = 0;              // bits: which hints have been understood
    int last = 0;                // the record last chosen
    void load();
    void store() const;
};
}  // namespace rv
