#pragma once
// Everything round the fight: the lamps and what they do with the music, the lasers, the props behind the crowd, the needle,
// the spindle; the frame's uniforms.
#include "game/frame.h"
#include "game/music_state.h"
#include "game/palette.h"

namespace rv {

struct View {               // the camera
    V3 eye{0, 17, 16}, at{0, 0, 0};
    float fov = 0.75f, shift = 0, bend = 0.0036f;
};

struct SideState {          // which world is where
    int side = 0;           // the ship's: 0 A, 1 B
    bool wave = false;      // a flip is rolling out
    V2 centre;
    float radius = 0, soft = 0.35f, glow = 0;
    bool split = false;     // the drop: both at once
    V2 normal{1, 0};
    float offset = 0, height = 2.4f;
};

class Stage {
public:
    void start(int record);
    void update(float dt, const MusicState& m, float hype, float drop, float build);  // drop 1 while the beat is dropped; build 0..1
    void draw(FrameU& f, DrawList& d, const MusicState& m, const View& v, const SideState& s, float needle, float needleDir, float time);
    float turn() const { return turn_; }
    int record() const { return rec_; }
    float calm = 0;         // 1: a break (pads, arms swaying)
    float needleGlow = 1;
    float needleOther = 0;  // the other side has a needle of its own
    float armUp = 0;        // 1: the arm is lifted off the record
    float quality = 1;

private:
    void arm(FrameU& f, DrawList& d, const MusicState& m, const View& v, const SideState& s, int side, float needle, float dir, float time);
    struct Laser { float on = 0, hue = 0, aim = 0; int from = 0; };
    int rec_ = 0;
    float turn_ = 0, hype_ = 0, drop_ = 0, build_ = 0, energy_ = 0;
    Laser laser_[32];
    int nextLaser_ = 0;
    float head_[8] = {};    // each lamp's brightness
    int beat_ = -1;
    Rng rng_{99};
};

}  // namespace rv
