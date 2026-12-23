#pragma once
// Arguments: argv on the desktop, the `args` extra of the intent on Android (debuggable builds only).
#include "core/base.h"
namespace rv {
struct Args {
    char scene[32] = "game";      // game | look | sheet | bench
    char shot[260] = "";          // a picture: written at frame --frames
    int frames = 0, strip = 1, stripStep = 6;
    int w = 2400, h = 1080;
    int record = 0, side = 0, tier = -1;
    float speed = 1, seconds = 0;
    bool offscreen = false, silent = false, noAudio = false, validate = false, fixed = false, fresh = false, noHud = false, taught = false;  // (taught: no hints)
    char bot[16] = "";
    char pick[64] = "";           // what the scene shows, its own words
    i64 seed = -1;
    char film[260] = "";          // with --fixed --offscreen: every frame into <film>.video.mp4 (ffmpeg), every sample into <film>.f32
    int stage = 0;
    float at = 0;                 // beats played before the first frame shown
    char phase[16] = "";          // play on, unseen, to: part1 pick1 part2 pick2 bossin boss drop runout
    char screen[16] = "";         // open on: title crate settings pause result over
    char net[40] = "";            // two players: host | join:a.b.c.d
    float breath = 1;             // the share of the scene's size drawn, held (pictures, measurements)
    char without[80] = "";        // measurements: parts of the picture left out
    int music = -1, effects = -1; // volumes, 0..100: films and measurements
    int newest = 0;               // pictures: pretend that this build number is the newest release
    int smooth = -1;              // smoothed edges: 0 never, 1 in calm frames, 2 always
    int msaa = 0, full = 0;       // measurements: samples a pixel; the full shaders on a small tier (or -1 the light ones on a big one)
    float mirror = -1;            // measurements: the mirror's size
    int netWrong = 0;             // tests: a guest's world goes another way every so many steps
    int netFreeze = 0;            // tests: a guest stands still once, for so many milliseconds
    int netLag = 0;               // tests: this side looks at the network only every so many milliseconds, unevenly
    char spv[200] = "";           // tests: compiled shaders from this folder instead of the embedded ones, where it has them
    bool flow = false;            // the bot goes through every screen of a whole set, then the game closes
    char cuts[200] = "";          // a build to start with: "harmony:3,splash:2" or "random:8"
};
bool parseArgs(int argc, char** argv, Args& a);
}  // namespace rv
