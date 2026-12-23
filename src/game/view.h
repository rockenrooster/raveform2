#pragma once
// The world as a picture: every ship, enemy, bullet and warning becomes records for the renderer; events become light, liquid,
// ripples and sparks.
#include "game/stage.h"
#include "sim/world.h"

namespace rv {

struct Fx {                    // something that happened and is still fading
    u8 kind = 0;               // 0 floor ring, 1 flash, 2 ring in the air, 3 zap, 4 laser, 5 text?, 6 pillar
    u8 side = 2;
    V3 pos;
    V3 to;
    V3 col;
    float t = 0, dur = 0.4f, size = 1, k = 0;
};

class Eye {                    // everything that must be remembered between frames to draw well
public:
    void reset();
    // Events since the last frame, as they come.
    void event(const sim::Event& e, const sim::World& w, DrawList& d, const SidePal* pal);
    void turn(V2 centre, int to);   // a flip rolls out from here
    void close();                   // the drop is over: its border leaves the record
    void settle(int to, bool dropping);  // straight to how it is (after a jump in time)
    bool closing() const { return splitOut > 0; }
    void update(float dt);
    void draw(const sim::World& w, DrawList& d, FrameU& f, const SideState& s, const MusicState& m, float ahead, float time, int me);

    SideState side;            // the flip's wave, the split
    float shake = 0, punch = 0, split = 0, flash = 0, hurt = 0;
    V4 shock[3];               // world x, z, radius (m), strength: turned into screen waves by the camera
    float splitIn = 0, splitOut = 0;  // the drop's border sliding in; out again
    float cheer = 0;           // the crowd has just shouted with the band
    int me = 0;
    bool told = false;       // the next flip of mine has been shown already
    float quality = 1;         // fewer sparks on small machines

private:
    void ring(V2 at, float size, float dur, V3 col, int side, float thick = 0.12f);
    void glow(V3 at, float size, float dur, V3 col, int side);
    void sparks(DrawList& d, V3 at, int n, float speed, V3 a, V3 b, int side, int kind = kSpark, float size = 0.045f, float life = 0.7f, float spread = 2, V3 dir = {0, 1, 0});
    void ink(DrawList& d, V2 at, float r, V3 col, float amount);
    void push(DrawList& d, V2 at, float r, float strength);
    void thump(DrawList& d, V2 at, float r, float speed);
    void cannons(DrawList& d, const SidePal* pal, int each);  // confetti from all round the rim
    void firework(DrawList& d, const SidePal* pal);
    Fx fx_[160];
    float inked_ = 0;                // how much of their colour the fallen of the swarm have poured out just now
    int fxAt_ = 0, partyBeat_ = -1, popped_ = 0;  // popped_: how many of the swarm burst in this frame
    bool finale_ = false;
    Rng rng_{31};
};

const char* foeName(sim::Foe f);
V3 singleColour(int single, int side);  // a single's own light
V3 cutColour(int cut);  // the stronger of its sleeve's two inks, as light

}  // namespace rv
