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

// The tune is the ship's (the first game's rule R2: every shot plays the next note of the lead, so holding fire plays the melody and letting go mutes it).
// The tune has a note on every one of its sixteenths, and a shot is the note that stands on its own: the ship by itself plays the eighths, a thumb the
// sixteenths as well. In the faster gears two or three shots share a sixteenth: `again` counts those after the first, which play it in the next octave.
constexpr int kTune = 128;  // sixteenths: eight bars
struct TuneAt { int step, again; };
inline int tuneAgain(int note) { return note > 81 ? note - 12 : note + 12; }  // (or down, where up would be shrill)
inline TuneAt tuneAt(i64 shot, int aBeat) {
    const i64 x = i64(std::floor(double(shot) * 4 / aBeat + 1e-6));
    int again = 0;
    while (again < 4 && i64(std::floor(double(shot - 1 - again) * 4 / aBeat + 1e-6)) == x) ++again;
    return {int(((x % kTune) + kTune) % kTune), again};
}

}  // namespace rv
