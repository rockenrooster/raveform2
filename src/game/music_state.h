#pragma once
// What the picture needs to know about the sound at the moment it is heard.
#include "core/math.h"

namespace rv {

struct LightCue {      // a note, as light: which of the song's voices, how high, how strong
    u8 voice = 0;      // 0 lead, 1 chord, 2 bass, 3 arp
    u8 side = 0;
    u8 pitch = 60;     // MIDI
    float vel = 1, len = 0.25f;  // seconds
};

struct MusicState {
    double beats = 0;          // heard, since the song's start
    float bpm = 120;
    float kick = 0, snare = 0, hat = 0, bass = 0, lead = 0, chord = 0, level = 0;
    float spec[64] = {};
    float wave[256] = {};
    LightCue cues[32];
    int cueCount = 0;
    float beatSeconds() const { return 60.0f / bpm; }
};

}  // namespace rv
