#pragma once
// Who and what there is: enemies, cuts, the shape of a record. The rules are in docs/DESIGN.md; numbers live here.
#include "core/band.h"
#include "core/math.h"

namespace rv::sim {

constexpr int kTick = 120;                     // steps a second
constexpr float kDt = 1.0f / kTick;
constexpr float kDisc = 26.0f, kEdge = 25.2f;  // the record; how far the ship may go
constexpr float kSpindle = 0.95f;
constexpr int kRecords = 10;
constexpr int kPlayers = 2;

enum class Foe : u8 {
    Tick, Note, Kick, Hat, Snare, Wobble, Wob2, Echo, Chord, Loop, Siren, Clap, Sub, Glitch, ArpHead, ArpBody, Peak, Drone, Phaser, Stereo, Mute,
    Crackle,             // the swarm (sim/swarm.cpp)
    Count
};
constexpr int kFoes = int(Foe::Count);
struct FoeDef {
    const char* name;
    float r, hp, speed;   // metres, shots of the first weapon, metres a second
    int score;
    float hype;           // share of the meter
    float cost;           // of the director's budget
    bool plays;           // the needle makes it fire
};
extern const FoeDef kFoe[kFoes];

enum class Cut : u8 {
    Harmony, Sustain, Sequencer, Laser, Delay,           // side A
    WideBrush, Splash, HeavyInk, Quills, Blot,           // side B
    Slipmat, Headphones, Crossfade, Backspin, Sidechain, HiHats, Subwoofer, Stereo, Encore, HypeMan, Feedback, Sampler, NeedleRider, Rewind,
    Count
};
constexpr int kCuts = int(Cut::Count);
struct CutDef {
    const char* name;
    const char* brief;    // for reading in a fight
    const char* what[3];  // what each level gives
    u8 side;              // 0 A, 1 B, 2 both
    u8 max;
    float weight;
    u32 colA, colB;       // its sleeve
};
extern const CutDef kCut[kCuts];
extern const Cut kRiffCut[kRiffs];  // which cut each instrument of the band is

// Mashups, the first game's fusions: two cuts with two dots each can be mixed into one. It is the gold ring of the next choice.
enum class Mash : u8 { LaserShow, Downpour, WallOfSound, Swarm, Turntablism, ChainReaction, Orchestra, Planetarium, StageDive, Count };
constexpr int kMashes = int(Mash::Count), kMashAt = 100;  // (in an offer: kMashAt + which)
struct MashDef { const char* name; const char* brief; Cut a, b; };
extern const MashDef kMash[kMashes];

// Singles, the first game's boosts: a small record lies on the big one for a while. Fly over it, and for a few bars something outrageous is true.
enum class Single : u8 { Rainbow, DoubleTime, Fireworks, Giant, SlowJam, Magnet, BlackHole, Lightning, Confetti, Chorus, Count };
constexpr int kSingles = int(Single::Count), kSingleAt = 10;  // (as a pickup: kSingleAt + which)
struct SingleDef { const char* name; const char* what; float beats; u32 col; };
extern const SingleDef kSingle[kSingles];

enum class Phase : u8 { LeadIn, Part1, Pick1, Part2, Pick2, BossIn, Boss, RunOut, Over };
enum class Mode : u8 { Set, After, Listen };

constexpr float kMixWindow = 0.095f;  // seconds round the beat that count as in the mix
struct RecordDef {
    const char* boss;
    float bossHp;
    Foe cast[8];          // who turns up, the earlier ones first
    int castN;
    float budget;         // of a phrase (sixteen beats), at its start
    float bulletSpeed;    // factor
};
extern const RecordDef kRecord[kRecords];

}  // namespace rv::sim
