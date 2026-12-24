#pragma once
// The instruments. A Patch says how one sounds; a Voice plays one note of it.
#include "audio/dsp.h"

namespace rv::snd {

enum class Kind : u8 { Analog, Fm, Modal, String, Vox };
enum class Wave : u8 { Saw, Square, Tri, Sine };
enum class Filt : u8 { Low12, Low24, Band, High };

struct Patch {
    Kind kind = Kind::Analog;
    float gain = 0.5f;
    float a = 0.003f, d = 0.3f, s = 0.6f, r = 0.15f;       // loudness
    // Analog.
    Wave wave = Wave::Saw, wave2 = Wave::Saw;
    float mix2 = 0;                                        // the second oscillator's share
    int semi2 = 12;
    int uni = 1;                                           // copies, up to 8
    float detune = 0.0f;                                   // semitones across all copies
    float spread = 0.6f;                                   // how wide they stand
    float pw = 0.5f, sub = 0, noise = 0;
    Filt filt = Filt::Low24;
    float cut = 1200, res = 0.15f, envAmt = 2, track = 0.5f;  // cutoff at middle C; octaves the envelope adds
    float fa = 0.002f, fd = 0.25f, fs = 0.2f, fr = 0.2f;
    float drive = 0;
    float pitchAmt = 0, pitchTime = 0.05f;                 // semitones the pitch falls from
    float glide = 0;                                       // seconds
    float lfoHz = 0, lfoCut = 0, lfoPitch = 0, lfoAmp = 0, lfoDelay = 0;
    float lfoBeats = 0;                                    // >0: the LFO follows the song, one turn in this many beats
    // FM: four operators, 1 the carrier; two stacks when `par`.
    float ratio[4] = {1, 1, 2, 1}, level[4] = {1, 0, 0, 0}, dec[4] = {1, 0.3f, 0.2f, 0.1f};
    float feedback = 0;
    bool par = false;
    // Modal: a struck body. body 0 bell, 1 bar (marimba), 2 plate, 3 glass, 4 steel pan, 5 piano.
    int body = 0;
    float ring = 1, bright = 0.5f, strike = 0.4f;
    // String.
    float damp = 0.4f, pick = 0.13f, stiff = 0.0f;
    // Vox.
    float vowel0 = 0, vowel1 = 0, vowelTime = 0.1f, breath = 0.1f, vib = 0.12f, size = 1;
};

struct Voice {
    const Patch* p = nullptr;
    bool on = false, held = false, going = false;          // going: let go of early, gone in a few hundredths of a second
    u8 part = 0;
    int age = 0;
    float note = 60, from = 60, vel = 1, len = 0;          // len: control blocks until note-off
    float level = 1;                                       // louder or softer without another touch (vel changes the colour too)
    float panL = 0.7f, panR = 0.7f;
    Env amp, fil;
    float gNow = 0;
    // Analog.
    f4 ph[2], inc[2], ph2[2], inc2[2], gl[2], gr[2];
    float subPh = 0, subInc = 0, pEnv = 0;
    Svf f1, f2;
    u32 seed = 1;
    float lfo = 0;
    // FM.
    float op[4], opInc[4], opEnv[4], opDec[4], fb = 0;
    // Modal.
    f4 y1[6], y2[6], c1[6], c2[6], mg[6], mr[6];
    int modes = 0, hit = 0;
    float hitLp = 0;
    // String.
    Line* line = nullptr;
    float period = 100, lp = 0;
    // Vox.
    f4 fa[2], fb2[2], fg[2], fk[2], fw[2], famp[2];
    float vph[3], vinc[3], vow = 0, vibPh[3];

    void start(const Patch& patch, float midi, float velocity, float pan, float lengthSec, float fromMidi, Line* str);
    void stop() { held = false, amp.off(), fil.off(); }
    void hush() { going = true, amp.r = Env::rate(0.012f), stop(); }
    // Adds one control block. `beat` for LFOs that follow the song; `cutMul` the player's hand on the filter.
    void run(float* l, float* r, double beat, float cutMul, float bend);
    bool dead() const { return !on; }

private:
    void runAnalog(f4* out, double beat, float cutMul, float bend);
    void runFm(f4* out, float bend);
    void runModal(f4* out);
    void runString(f4* out, float bend);
    void runVox(f4* out, float bend);
};

}  // namespace rv::snd
