#pragma once
// The music the player builds (the first game's best idea, on a record): every cut that acts by itself is an instrument with a pattern
// of two bars, one turn of the needle, for each of its levels. The ship's weapons go off on these steps (sim/world.cpp), the band plays
// them (audio/engine.cpp), and they are pressed onto the record's label, where the needle reads them (game/view.cpp).
#include <cmath>

#include "core/base.h"

namespace rv {

enum RiffId { RiffHats, RiffStab, RiffRun, RiffTom, RiffPump, RiffSplash, RiffSub, RiffZap, RiffCrowd, RiffRoll, RiffWarm, RiffClap, kRiffs };
struct RiffDef {
    const char* name;
    int side;            // 0 A, 1 B, 2 both
    const char* pat[3];  // a sign a sixteenth, as in audio/song.h: 16, a '|', 16. (SIDECHAIN's is the song's own kick drum: here only its ghosts count.)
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

// The tune is the ship's (the first game's rule R2: holding fire plays the melody, releasing it mutes the lead). A shot on `beat`, `every` beats
// after the one before, plays the note of the tune that has begun since: the sixteenth it is written on, or -1 when none has. (By itself the
// ship fires on the eighths: a note written between two of them comes a sixteenth late, but it comes.)
constexpr int kTune = 128;  // sixteenths: eight bars
template <class Begins>
inline int tuneStep(double beat, double every, int len, Begins begins) {
    const double at = beat * 4, back = every * 4 > 2 ? 2.0 : every * 4;
    for (i64 x = i64(std::floor(at + 1e-6)); double(x) > at - back + 1e-6; --x) {
        const int k = int(((x % len) + len) % len);
        if (begins(k)) return k;
    }
    return -1;
}

}  // namespace rv
