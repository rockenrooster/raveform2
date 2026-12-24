#pragma once
// One record being played: ships, enemies, everything that flies. Fixed steps of 1/120 s of the song's time; the same inputs
// give the same run on every machine (no clock, no libm, no allocation after start).
#include "sim/defs.h"

namespace rv::sim {

struct In {                  // what one player does this step
    V2 move;                 // length up to 1
    V2 aim;                  // length up to 1; 0: the ship aims for itself
    bool flip = false, drop = false;  // pressed this step
    bool pause = false;      // two players: the record stops after this step (the world itself does not care)
    i8 mix = -1;             // a flip on the beat? 0 no, 1 yes, as the hand saw it; -1: judged by this step
    i8 pick = -1;            // a cut chosen
};

struct Enemy {
    Foe type = Foe::Tick;
    u8 side = 0;             // 0 A, 1 B, 2 both
    u8 state = 0;
    u8 flags = 0;
    bool on = false;
    V2 pos, vel, home, dir;
    float hp = 1, hp2 = 0, hpMax = 1;
    float t = 0;             // beats in this state
    float age = 0;           // beats alive
    float y = 0, vy = 0;     // tossed into the air
    float stun = 0;          // beats
    float birth = 0;         // beats until it is up (it rises out of the groove)
    float flash = 0;
    float spin = 0;
    double playAt = -1;      // it sounds on this beat, the one after the needle has touched it (a note of the tune: on its own sixteenth)
    double fireAt = -1;      // and fires on this one: always a beat, from record 4 on also between two
    float height = 0.5f;     // its note
    i16 link = -1;           // who it follows or is tied to
    u16 id = 0;
    float k = 0;             // its own number
    V2 trail[3];             // ECHO's copies
};
enum EnemyFlag : u8 { kMelody = 1, kElite = 2, kTold = 4, kRush = 8, kGold = 64 };  // (a crackle keeps its colour in the bits 16 and 32; gold: big, tough, and a single inside)

struct Shot {                // ours
    bool on = false;
    u8 side = 0, kind = 0;   // 0 bolt, 1 brush, 2 quill, 3 blot (falling), 4 echo of a bolt, 5 a caught bullet
    u8 owner = 0;
    V2 pos, vel;
    float r = 0.3f, dmg = 1, life = 1;
    bool accent = false;     // the heavy one: side A's on a strong note of the tune, side B's on the beat
    u8 tone = 0;             // which note (MIDI), 0 for those between
    u8 hue = 0;              // RAINBOW's and CONFETTI's: 1..6 round the colours
    bool spent = false;      // FIREWORKS: it has burst
    int pierce = 0;
    u16 last[3] = {};        // whom it has hit
    float t = 0;
};
struct Bullet {              // theirs
    bool on = false;
    u8 side = 0, kind = 0;   // 0 round, 1 fast sliver, 2 slow and big, 3 a tile (Jackpot), 4 a light spot (Mirrorball)
    V2 pos, vel;
    float r = 0.30f, life = 8, t = 0;
};
struct Beam {                // a line that will hurt, then does
    bool on = false;
    u8 side = 0, kind = 0;
    V2 a, b;
    float w = 0.3f, warn = 1, live = 0.5f, warn0 = 1;  // beats
    i16 owner = -1;
    float spin = 0, len = 0, ang = 0;  // turns about `a` (radians a beat)
};
struct Blast {               // a disc on the floor that fills, then bursts
    bool on = false;
    u8 side = 0, kind = 0;   // kind 1: ours
    V2 pos;
    float r = 2, warn = 1, warn0 = 1, dmg = 0;
};
struct Ring {                // a wave running outward, with a gap
    bool on = false;
    u8 side = 0, kind = 0;   // kind 0 hurts, 1 only shows
    V2 pos;
    float rad = 0, speed = 8, w = 0.5f, gap = 0, gapW = 0, max = 30;
    float warn = 0;          // beats until it starts
    i8 from = -1;            // the headliner's part it will start from
};
struct Pickup {
    bool on = false;
    u8 kind = 0;             // 0 a cell, 1 hype, from kSingleAt on a single
    V2 pos;
    float t = 0;
};
struct Loot {                // a note the fallen leave: worth `v` toward the next cut
    bool on = false;
    u8 v = 1;
    V2 pos, vel;
    float t = 0;
};
struct Trio {                // three cuts on the record round a player, wherever the fight is: stay in one for two beats to take it
    bool open = false;
    double from = 0, to = 0;
    V2 at[3];
    float hold[3] = {};
};
constexpr float kOrbR = 1.75f, kOrbHold = 2.0f;
// How many cuts a set carries when it comes to a record (0..9): measured with the bots.
constexpr int cutsBy(int record) { return record <= 0 ? 0 : (record < 3 ? 1 + 8 * record : 9 + record * 47 / 10); }

struct Whirl { bool on = false; u8 side = 0; V2 pos; float t = 0; int lv = 1; int bursts = 1; };  // lv 9: the single BLACK HOLE

struct Player {
    bool here = false, down = false;
    V2 pos{0, 9}, vel;
    float ang = -kPi / 2;    // the way it looks
    V2 aimAt{0, -1};
    bool firing = false, aimed = false;
    i16 target = -1;
    u8 side = 0;
    int cells = 5, cellsMax = 5;
    float safe = 0;          // seconds it cannot be hurt
    float flipWait = 0;      // beats until the next flip
    float fresh = 0;         // beats of extra damage after a flip
    float hype = 0;
    // The first game's chain: every note gathered makes everything worth one times more, for the whole run and without an end; a hit takes half of it.
    i64 score = 0, chain = 0;
    i64 mark = 0, own = 0;   // this record's part, as if the chain had begun with it: what the certification goes by
    int rewinds = 1;
    int kills = 0, flips = 0, mixes = 0, hits = 0, drops = 0;
    float bestHype = 0;
    u8 cut[kCuts] = {};
    float charge = 0;        // beats the needle's gift lasts
    float muted = 0;
    float hatAng = 0, hatOut = 0;  // the cymbals of HI-HATS: where they are, how far they have leapt out on their note (0..1)
    float hats() const { return 2.5f + 2.6f * hatOut; }
    int quillN = 0;
    float sinceKill = 0;
    float revive = 0;        // down: beats the partner has stood by (two players)
    double flipAt = -99;     // the beat of the last flip, when it was in the mix
    V2 past[96];             // where it was (for DELAY), one a tick, ring
    V2 pastAim[96];
    int pastAt = 0;
    u16 mash = 0;            // mashups, a bit each
    float single[kSingles] = {};  // beats each single still plays
    bool on(Single k) const { return single[int(k)] > 0; }
    int lv(Cut c) const { return cut[int(c)]; }
    bool has(Mash m) const { return (mash >> int(m)) & 1; }
    int steps = 2;           // shots a beat just now (the band plays the same ones)
    float xp = 0;            // notes gathered toward the next cut
    int level = 0, owed = 0; // cuts earned; those still to be offered
    float need() const { return 42.0f + 8.4f * float(level) + 0.18f * float(level * level); }
    void earn(double v) { score += i64(v * double(1 + chain)), mark += i64(v * double(1 + own)); }
};

enum class Ev : u8 {
    Shoot, Brush, Hit, Kill, Pop, Bullet, Play, Ahead, Spawn, Flip, Mix, FlipDeny, Hurt, Shielded, Down, RewindUse, Cell, HypeFull, BuildStart, DropStart, DropEnd, Blast,
    BlastWarn, Beam, BeamWarn, Ring, Laser, Zap, Toss, Dash, Teleport, Phase, Cue, Pickup, BossIn, BossPart, BossPhase, BossHurt, BossDead, Clear, Choice, Taken, Slam, Mute, SideFlood, Shard,
    Over, Revive, Together, Land, Loot, Level, Crowd, Rise, Single, SingleIn, Count
};
enum class Why : u8 { Body, Bullet, Beam, Blast, Ring, Boss, Flood, Swarm, Count };  // what hurt a player
struct Event {
    Ev type = Ev::Hit;
    u8 a = 0, b = 0;
    u8 side = 0;
    V2 pos, dir;
    float v = 0, w = 0;
    double beat = 0;
};

struct BossPart {
    bool on = false, open = true;  // open: it can be hurt fully (else a quarter)
    u8 side = 2;
    u8 kind = 0;
    V2 pos;
    float r = 1, y = 0;
    float ang = 0, tilt = 0;
    float hp = 0, hpMax = 0;       // its own, when it can be broken
    float flash = 0;
    float k = 0, k2 = 0;
};
struct Boss {
    bool on = false, dead = false;
    int id = 0;
    int phase = 0;
    float hp = 1, hpMax = 1;
    float t = 0;                   // beats in the state
    int state = 0, step = 0;
    double from = 0;               // the beat it came in
    V2 pos, vel, anchor;
    float ang = 0, k = 0, k2 = 0;
    BossPart part[14];
    int parts = 0;
    float flash = 0;
    float dying = 0;               // beats since it broke
    float needleShift[2] = {0, 0}; // it may scratch the needle (radians)
    float needleRate = 1;
    u8 eaten = 0;                  // SILENCE: which layers of the song it holds (a bit a shard): drums, bass, chords, pads and runs
    int given = 0;                 // MIRRORBALL: shots that struck it
};

// The swarm dances in figures (sim/swarm.cpp).
enum class Shape : u8 { Figure, Wave, Galaxy, Groove, Spear, Rim, Pour };
struct Flock {
    bool on = false;
    Shape shape = Shape::Figure;
    u8 side = 0, fig = 0, next = 0, hue = 0;  // the figure it is, the one it turns into on the bar line; its colour
    i16 n = 0, left = 0;           // how many it began with, how many there are
    V2 at, dir{1, 0};
    float turn = 0, r = 4, t = 0, k = 0;  // t: beats it has danced
};

struct Pend { double at = -1; Foe f = Foe::Tick; u8 n = 0, side = 0; };
struct Director {
    Pend pend[24];
    int phrase = 0;                // sixteen beats each
    double riseAt = -1;            // when the song begins to build toward its own drop
    double nextAt = 0;
    double cellAt = 0;
    double singleAt = -1;          // when the next single is laid down
    u16 played = 0;                // which have been, a bit each: all of them once before one comes again
    double goldAt = -1;            // when the golden one comes
    double floodAt = -1;           // the side is about to end
    u8 floodSide = 0;
    int kinds = 1;                 // how much of the cast has been seen
};

struct HookNote { float beat; u8 pitch; float len; };

struct Setup {
    int record = 0;
    Mode mode = Mode::Set;
    int level = 1;                 // 0 chill, 1 club, 2 warehouse
    float bpm = 120;
    u64 seed = 1;
    int players = 1;
    HookNote hook[80];
    int hooks = 0;
    u8 tune[kTune] = {};           // the tune's note on each sixteenth of its eight bars: every shot is the one on its own (core/band.h)
    bool strong[kTune] = {};       // those that carry the melody
    u32 kick[2] = {};              // the sixteenths of two bars each side's kick drum falls on: SIDECHAIN's
    int stage = 0;                 // afterhours: how many before this one
};

// Shots a beat of the first weapon by the SEQUENCER's level: a thumb on the stick, and the ship aiming for itself (half of it, as in the
// first game: the owner's rule). All on the song's grid: sixteenths, triplets, thirty-seconds.
constexpr int kThumbSteps[4] = {4, 6, 8, 12}, kAutoSteps[4] = {2, 4, 6, 8};

constexpr int kMaxFlocks = 28;
RV_INLINE float dustNote(int record) { return 0.12f / (1 + 0.22f * float(record)); }  // how often one of the swarm leaves a note: the later, the more of them fall
constexpr int kMaxEnemies = 560, kMaxShots = 512, kMaxBullets = 720, kMaxBeams = 40, kMaxBlasts = 48, kMaxRings = 24, kMaxLoot = 224;

struct World {
    // ---- state (copied whole for a rewind) ----
    Setup setup;
    Rng rng;
    i64 tick = 0;
    double beat = 0, start = 0;    // the song's; where the phase began
    float dBeat = 0;               // beats a step
    float drag = 1;                // SLOW JAM: how fast everything of theirs goes
    bool sparkling = false;        // a spark's own kill does not sparkle (CONFETTI)
    int bursting = 0;              // FIREWORKS: bursts left in this step
    float surge = 1;               // how fast what comes at us moves just now: it leaps on the beat and glides until the next (1 over a beat)
    Phase phase = Phase::LeadIn;
    double phaseEnd = 0;
    Player p[kPlayers];
    int players = 1;
    Enemy e[kMaxEnemies];
    int enemies = 0;               // slots in use (some may be off)
    Flock flock[kMaxFlocks];
    int dust[2] = {0, 0};          // crackles on each side
    u16 nextId = 1;
    Shot s[kMaxShots];
    int shots = 0;
    Bullet b[kMaxBullets];
    int bullets = 0;
    Beam beam[kMaxBeams];
    Blast blast[kMaxBlasts];
    Ring ring[kMaxRings];
    Pickup pick[8];
    Whirl whirl[4];
    Loot loot[kMaxLoot];
    Trio trio[kPlayers];
    Boss boss;
    Director dir;
    int offer[kPlayers][3];        // cuts on the table
    bool chosen[kPlayers];
    bool dropping = false, building = false;
    // The song's own way up, once in every part (the first game's groove, build, drop, break): four bars it climbs and the swarm gathers round the
    // rim, then it drops by itself. A press on DROP brings the drop forward, and it lasts the longer.
    bool rising = false, own = false;  // own: this drop is the song's and costs no hype
    double riseFrom = 0;
    float kept[kPlayers] = {};         // the hype there was when it began to climb
    double dropFrom = 0, dropTo = 0;  // the drop's beats
    int dropBy = 0;
    bool over = false, won = false;
    int alive[2] = {0, 0};
    i64 runScore = 0;              // before this record

    // ---- events for the picture and the sound ----
    static constexpr int kEvents = 1024;
    Event ev[kEvents];
    int evs = 0;

    void begin(const Setup& s, const Player* carry, int n, double fromBeat);
    void step(const In* in);
    float needle(int side) const;              // its angle now
    float needleAt(int side, double beat) const;
    float needleDir(int side) const { return side ? -1.0f : 1.0f; }
    u64 hash() const;

    // ---- inside ----
    void emit(Ev t, V2 at, V2 dir = {}, float v = 0, float w = 0, int a = 0, int b = 0, int side = 2, double beat = -1);
    Enemy* spawn(Foe f, V2 at, int side, float birth = 1.0f);
    void hurt(int i, float dmg, V2 from, int who, bool ghostToo = false);
    void kill(int i, int who);
    void hurtBoss(int part, float dmg, V2 at, int who);
    void hurtPlayer(int i, V2 from, Why why);
    void area(V2 at, float r, float dmg, int side, int who, float push);
    void fire(V2 at, V2 vel, int side, int kind = 0, float r = 0.30f);
    void fan(V2 at, float ang, int n, float spread, float speed, int side, int kind = 0);
    void ringOf(V2 at, int n, float speed, int side, float turn = 0, int kind = 0);
    Beam* line(V2 a, V2 b, float w, float warn, float live, int side, int owner = -1);
    void burst(V2 at, float r, float warn, int side);
    Ring* wave(V2 at, float speed, float w, int side, float gap = 0, float gapW = 0, float max = 30, float warn = 1);  // told a beat ahead
    Shot* shoot(int who, int kind, V2 at, V2 vel, float dmg, float r, float life, int pierce);
    int nearest(V2 at, int side, float within, bool boss) const;  // an enemy; kMaxEnemies + part for the boss
    V2 where(int target) const;
    const Player& closest(V2 at, int side) const;
    bool seen(int side) const;                 // someone is on this side
    float hard() const;                        // how the difficulty scales harm
    float thin() const;                        // what share of the bullets a pattern asks for really flies
    float hpScale() const;
    char bandAt(int riff, int level, int side, i64 sixteenth) const;  // what an instrument of the player's band plays there (core/band.h; SIDECHAIN: the song's kick)
    float pitch(u8 tone) const;                // where a note lies in the tune's range, 0..1
    V2 inside(V2 q, float r = 25.0f) const;

    void glide(Player& q, V2 move) const;       // a step of moving (also used to draw a ship ahead of its world)
    void stepPlayer(int i, const In& in);
    void stepTwo();                            // what two players have between them
    void doFlip(int i, bool onBeat);
    void doDrop(int i);
    void weapons(int i, bool on16, i64 n16);
    void stepShots();
    void stepEnemies();
    void stepHazards();
    void stepDirector();
    void phaseTo(Phase ph);
    void deal(int i);                          // three cuts onto a player's table
    void openTrio(int i, float beats);
    void pack(Player& to, int cuts, u64 seed);  // as somebody who came here record by record
    void stepTrio(int i);
    void spill(V2 at, int value);
    void lay(int kind, V2 at);                 // a pickup on the record
    void grant(int i, Single k);
    void singles(int i, i64 n16, bool on16);   // what the ones that play do
    void stepLoot();
    void take(int i, int cut);
    void gain(Player& q, int what);            // a cut's next dot, or a mashup
    void clearAll(bool reward);
    void addHype(int i, float v);
    bool active(int side) const { return dropping || seen(side); }

    // swarm.cpp
    V2 slot(const Flock& f, float u) const;
    int muster(Shape shape, int n, int side);  // so many of them, in a figure; -1: no room
    void disband(int id);
    void stepFlocks();
    void stepCrackle(Enemy& x, V2 n, float dist, bool live);
    void crowd();
    // director.cpp
    void rise();
    void hush();                               // nothing of theirs flies any more: the last bar before a drop
    void phrase(bool heavy);
    void rush(int k);
    void squad(Foe f, int n, int side);
    void later(double at, Foe f, int n, int side);
    void melody(int side, int notes, double startBeat);
    // boss.cpp
    void bossBegin();
    void bossStep();
    void bossDie();
    int addPart(int kind, float r, int side, float hp = 0);
    float bossT() const { return float(beat - boss.from); }
};

struct Bot {                       // plays by itself: tests, the title's demonstration
    int skill = 1;                 // 0 a child, 1 steady, 2 good
    Rng rng{77};
    V2 way;
    float think = 0, react = 0;
    double trioSeen = -1;          // the three cuts it is thinking about, and the one it wants
    int pref = 0;
    In play(const World& w, int who);
};

}  // namespace rv::sim
