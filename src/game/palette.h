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
};
constexpr int kRecords = 10;
const RecordLook& recordLook(int i);
}  // namespace rv
