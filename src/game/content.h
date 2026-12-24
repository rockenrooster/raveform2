#pragma once
// What the app shows: the look scenes while the engine was made, the game itself. The app owns the window, the clock and the
// renderer; the content fills a frame.
#include "core/args.h"
#include "forge/font.h"
#include "game/frame.h"

namespace rv {

struct Env {
    int w = 2400, h = 1080;                 // pixels, as the player holds it
    float dp = 2.5f;                        // pixels a dp
    float left = 0, right = 0, top = 0, bottom = 0;  // unsafe edges, pixels
    float hz = 60;
    int tier = 3;                           // the effects in use
    bool touch = false;
};

struct Input {
    enum Type { Down, Move, Up, Key, KeyUp, Mouse, PadAxis, PadDown, PadUp } type = Down;
    i64 id = 0;                             // finger; -1 the mouse
    float x = 0, y = 0;                     // pixels
    int key = 0;                            // SDL key code or pad button / axis
    float v = 0;
};

struct Picture {                            // one frame, filled in
    FrameU f;
    DrawList d;
    Post post;
    Ground ground;
};

class Content {
public:
    virtual ~Content() = default;
    virtual bool init(const Args& a, const Env& e, const ModelPack& m, const FontPack& f) = 0;
    virtual void resize(const Env& e) = 0;
    virtual void input(const Input& i) = 0;
    virtual void frame(float dt, Picture& p) = 0;
    virtual void mix(float* stereo, int frames) = 0;  // the audio thread
    virtual void background(bool away) = 0;
    virtual void latency(float seconds) = 0;          // from mix() to the ear
    virtual void display(float) {}                    // from frame() to the glass
    virtual float soundLoad() const { return 0; }     // what share of its time the sound needs
    virtual bool done() const = 0;                    // it wants to close
    virtual int wantTier() = 0;                       // a tier to change to, or -1
    virtual void report() {}                          // measurements: a line about the sound
    virtual double gliding() const { return 0; }      // measurements: the beat at which the picture's needle stands
    virtual void tooSlow() = 0;                       // even the smallest picture comes late
    virtual bool wantCalm() = 0;                      // the ground should be cleared
};
Content* makeLook();
Content* makeGame();

}  // namespace rv
