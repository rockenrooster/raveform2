#pragma once
// The music the player builds (the first game's best idea, on a record): every cut that acts by itself is an instrument with a pattern
// of two bars, one turn of the needle, for each of its levels. The ship's weapons go off on these steps (sim/world.cpp), the band plays
// them (audio/engine.cpp), and they are pressed onto the record's label, where the needle reads them (game/view.cpp).
#include "core/base.h"

namespace rv {

enum RiffId { RiffHats, RiffStab, RiffRun, RiffTom, RiffPump, RiffSplash, RiffSub, RiffZap, RiffCrowd, kRiffs };
struct RiffDef {
    const char* name;
    int side;            // 0 A, 1 B, 2 both
    const char* pat[3];  // a sign a sixteenth, as in audio/song.h: 16, a '|', 16
};
extern const RiffDef kRiff[kRiffs];
constexpr int kRiffSteps = 32;

// What a level of it plays on a sixteenth, counted from the song's beginning: the sign, or 0 for a rest or a note still held.
inline char riffAt(int riff, int level, i64 sixteenth) {
    if (level <= 0) return 0;
    const int k = int(sixteenth & (kRiffSteps - 1));
    const char c = kRiff[riff].pat[minv(level, 3) - 1][k + (k >= 16 ? 1 : 0)];
    return c == '.' || c == '-' ? char(0) : c;
}

}  // namespace rv
