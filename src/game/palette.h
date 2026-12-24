#pragma once
// The ten records' two worlds: colours, what stands round them, how the lights move.
#include "game/frame.h"

namespace rv {

struct RecordLook {
    const char* title;
    SidePal side[2];
    Mdl prop[2];          // what stands behind the crowd on each side
    int props[2];
    float propR[2], propScale[2];
    int label;            // the label's design
    int needle[2];        // which accent the needle's light has: under pearl the one that stands out best from it
};
constexpr int kRecords = 10;
const RecordLook& recordLook(int i);
// Which of a side's accents a player's ship wears: the first player's own (3 on A, 1 on B); the second's, the one that differs most from it.
int djAccent(const SidePal& p, int side, int dj);
}  // namespace rv
