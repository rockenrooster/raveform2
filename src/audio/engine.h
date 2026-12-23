#pragma once
// STYLUS: the band, the DJ and the desk. The game calls from its own thread; mix() runs on the sound card's. Commands and
// cues cross between them through two lock-free queues.
#include <atomic>
#include <thread>

#include "audio/fx.h"
#include "audio/song.h"

namespace rv::snd {

template <typename T, int N>
class Queue {  // one writer, one reader
public:
    bool push(const T& t) {
        const u32 w = w_.load(std::memory_order_relaxed);
        if (w - r_.load(std::memory_order_acquire) >= u32(N)) return false;
        v_[w % u32(N)] = t;
        w_.store(w + 1, std::memory_order_release);
        return true;
    }
    const T* peek() const {
        const u32 r = r_.load(std::memory_order_relaxed);
        return r == w_.load(std::memory_order_acquire) ? nullptr : &v_[r % u32(N)];
    }
    void pop() { r_.store(r_.load(std::memory_order_relaxed) + 1, std::memory_order_release); }

private:
    T v_[N];
    std::atomic<u32> w_{0}, r_{0};
};

// A note or a hit, told to the picture with the beat it is heard on.
struct Cue {
    double beat = 0;
    Role role = Role::Kick;
    u8 side = 0, pitch = 60;
    float vel = 1, len = 0.2f;  // seconds
};

struct Heard {                  // where the music is at the listener's ear
    double beat = 0;
    float bpm = 120, speed = 1;
    bool playing = false;
};

class Engine {
public:
    ~Engine();
    void init(bool wait);                   // draws the one-shots on threads; `wait` until they are done (tools)
    bool ready() const { return built_.load() == kBuilders; }

    // ---- From the game's thread ----
    void play(int song, double fromBeat, int level, int side);
    void stop(float fade);
    void level(int lv, double atBeat);      // the intensity from that beat on, with a fill before it
    void side(int s);                       // the flip: the other arrangement, now
    void build(double fromBeat, double dropBeat);   // the roll and the riser; the drop lands on dropBeat
    void dropEnds(double atBeat, int lv);
    void gun(bool on) { gun_.store(on, std::memory_order_relaxed); }
    void band(int riff, int level) { riff_[riff].store(level, std::memory_order_relaxed); }  // the player's own instruments
    // In play the tune is the ship's: its shots play it, and the kick drum is only hinted at until a cut brings it. Without (menus, LISTEN) the band
    // plays everything by itself.
    void byShots(bool on) { byShots_ = on; }
    // SILENCE holds layers of the song (a bit each: drums, bass, chords, pads and runs): what the player plays is left.
    void eaten(int layers) { eaten_ = layers; }
    void stereo(int level) { wide_ = level; }          // the tune twice, one to each side
    // What the cuts make of the ship's own instrument: more voices, a longer echo, longer notes, an octave below.
    void gunSound(int voices, int echo, int hold, int deep) { gunVoices_ = voices, gunEcho_ = echo, gunLong_ = hold, gunDeep_ = deep; }
    void gunSteps(int aBeat) { gunSteps_.store(aBeat, std::memory_order_relaxed); }  // shots a beat: 1, 2, 4, 6, 8, 12, 16
    void needle(double beat, float height, float pan, float vel);  // an enemy's note as the needle crosses it; height 0..1
    void shot(int id, float gain, float pan = 0, float semis = 0, double beat = -1, bool dry = false);
    void tone(float height, float gain, float pan);  // a pluck in the song's key (pickups, counting up)
    void speed(float to, float seconds);    // the turntable's motor: 1 plays, 0 stands still
    void rewind(float seconds, double toBeat);  // spins the last sound backwards for `seconds`, then goes on from there
    void muffle(float hz, float seconds);   // 20000: clear
    void volumes(float master, float music, float effects);
    void crackle(float gain);
    void crowd(float gain);                 // the bed of voices under everything

    Heard heard(double now, float latency) const;
    bool cue(double heardBeat, Cue& out) {  // the next cue already heard
        const Cue* c = cues_.peek();
        if (!c || c->beat > heardBeat) return false;
        out = *c;
        cues_.pop();
        return true;
    }
    // The last 256 samples (for the waveform) and 64 bands of the spectrum, of what is heard now.
    void look(float latency, float* wave256, float* spec64, float& loud);
    const Song* current() const { return shown_.load(); }
    float worstMs() const { return worst_.load(); }
    float load() const { return load_.load(); }

    void mix(float* stereo, int frames);    // the sound card's thread

    // For the tools: one part alone (-1 all), everything at one level.
    // A loudspeaker waits for it: when a buffer takes too much of its time, fewer voices play until there is room again. (Not in renders:
    // they are the same however long they take.)
    void live(bool on) { live_ = on; }
    int seats() const { return seats_.load(std::memory_order_relaxed); }
    void census(char* out, size_t n) const;  // which parts had the most voices when the most played (development builds)
    int solo = -1;
    int mashSide = -1;
    bool raw = false;                       // no hall, no glue, no ceiling: to measure a part
    static float trimNow(int song, int part);
    const char* partName(int i) const { return i < int(parts_.size()) ? parts_[size_t(i)].p->name : ""; }
    int partCount() const { return int(parts_.size()); }

private:
    struct Cmd { u8 op; int i = 0; float a = 0, b = 0, c = 0, d = 0; double t = 0; };
    struct Hit { const Sample* s = nullptr; float pos = 0, inc = 1, gl = 0, gr = 0, send = 0; int wait = 0; int part = -1; bool dry = false, music = false; float cutHz = 0; Pole lp; };
    struct Track {                     // a part being played
        const Part* p = nullptr;
        std::vector<Step> steps, steps4, up[2];   // (up: a riff's second and third level)
        std::vector<i16> at, at4, upAt[2];      // sixteenth -> step
        float gain = 1;
        float last = -1;               // the last note, for glides
        double heldFrom = 0, heldTo = -1;  // the long note sounding (or that would sound, on the other side)
        int heldStep = -1;
        St buf;
        Chorus cho;
        bool used = false;
    };
    // from: 0 the pattern, 1 the drop's, 2 and 3 a riff's; len: beats it is held, 0 as written; midi: this note, whatever the step says.
    struct Due { double beat; int track, step; u8 from; float vel = 1; i8 oct = 0; float len = 0; u8 midi = 0; i8 pan = 0; };  // pan: added, in tenths

    static constexpr int kBuilders = 4;
    void block(St& out);
    void run(const Cmd& c);
    void sixteenth(i64 n);
    void shoot(int track, double beat, int aBeat, float swing);   // the notes of the ship's shots in this sixteenth
    void tuneNote(int gun, int lead, int step, double when, float vel);
    int under(int midi, double beat, int which) const;            // a chord tone a third or more below a note of the tune
    int line(int side, i64 sixteenth, double beat, int top) const;  // the running line of chord notes, kept below it
    void add(const Due& d) { if (dues_ < 256) due_[dues_++] = d; }
    void playStep(int track, const Step& s, double beat, bool four, float restBeats);
    void voice(int track, const Patch& p, float midi, float vel, float pan, float seconds);
    void swarm(float midi, float vel, float pan);
    void master();
    void hit(int track, int shot, float vel, float pan, int delay, float semis);
    bool partOn(const Part& p, int lv) const;
    void tell(Role r, int side, int pitch, float vel, float len, double beat);
    void load(int song);
    void clearVoices();
    const ChordDef& chordAt(double beat) const;

    Bank bank_;
    std::thread builders_[kBuilders];
    std::atomic<int> built_{0};
    Queue<Cmd, 1024> cmds_;
    Queue<Cue, 1024> cues_;
    std::atomic<bool> gun_{false}, byShots_{false};
    std::atomic<int> eaten_{0}, wide_{0};
    float left_[4] = {1, 1, 1, 1};                       // how much of each layer is left
    std::atomic<int> gunSteps_{4};
    std::atomic<int> riff_[kRiffs] = {};                 // the levels of the player's band
    std::atomic<int> gunVoices_{0}, gunEcho_{0}, gunLong_{0}, gunDeep_{0};
    int riffHad_[kRiffs];                                // as the sound thread last knew them, and the beat each last grew
    double riffFrom_[kRiffs] = {};
    std::atomic<const Song*> shown_{nullptr};
    std::atomic<float> worst_{0}, load_{0};

    // The sound card's side.
    const Song* song_ = nullptr;
    int songAt_ = 0;
    float out_[2 * kBlock] = {};  // the block being handed out
    int outAt_ = kBlock;
    float clear_[2] = {};        // presence of side A and B, decibels
    Shelf clearLo_[2], clearHi_[2];
    std::vector<Track> parts_;
    static constexpr int kSeats = 84;    // voices at once; the other places are for those that are being let go of
    Voice v_[96];
    std::atomic<int> seats_{kSeats};
    std::atomic<bool> live_{false};
    int easy_ = 0, lowest_ = kSeats;
    Voice* least(int& used);           // the one to miss least, and how many play
    int most_ = 0;
    u8 mostBy_[48] = {};   // (47: the needle's notes)
    float faint_ = 0;      // the share of them nobody could hear
    Line strings_[16];
    int nextString_ = 0;
    Hit h_[96];
    Due due_[256];
    int dues_ = 0;
    double beat_ = 0, perBlock_ = 0;
    i64 last16_ = -1;
    bool rolling_ = false;
    int lv_ = 1, lvNext_ = -1;
    double lvAt_ = 0;
    int side_ = 0;
    double buildFrom_ = -1, dropAt_ = -1, dropEnd_ = -1;
    int lvAfter_ = 2;
    double kickAt_ = -100;             // seconds, for the ducking
    float kickDeep_ = 1, kickNow_ = 1;  // how far it pushes the others down; how much of the song's own kick is heard
    i8 leads_[3][3] = {}, arp_[2] = {};  // the parts that sing the tune (side A, B, the drop; the main one first), and that run beneath it
    int tuneLow_ = 60;                 // its lowest note
    double swarmAt_[128] = {};         // when each pitch of the swarm's own notes began last
    float swarmLoad_ = 0;              // how many of them lately
    float lift_ = 1;                   // a drop is louder
    float swarmEnv_ = 0, swarmG_ = 1;  // their level, and what holds it under the song
    double time_ = 0;
    float fade_ = 1, fadeStep_ = 0;
    int gunStep_ = 0;
    float gunCut_ = 1;
    u32 rnd_ = 1;

    Reverb hall_, room_;
    Echo echo_;
    Isolator iso_[2];
    Svf master_[2], hp_[2];
    float muffle_ = 20000, muffleTo_ = 20000, muffleRate_ = 1;
    float sweep_ = 20;
    Glue glue_;
    Limiter lim_;
    Pole dc_;
    Svf exLow_, exBand_;
    Shelf air_, shine_, fxTop_;
    Svf top_;
    float volM_ = 1, volMu_ = 1, volFx_ = 1;
    float crackle_ = 0, crackleTo_ = 0, crackPos_ = 0, bed_ = 0, bedTo_ = 0, bedPos_ = 0;
    float riser_ = 0, riserPh_ = 0;
    Svf riserF_;

    // The turntable: what the band plays goes through here at the platter's speed.
    static constexpr int kPlat = 256;
    float pl_[kPlat]{}, pr_[kPlat]{};
    i64 made_ = 0;
    double read_ = 0;
    float speed_ = 1, speedTo_ = 1, speedStep_ = 0;
    // What was heard, for the rewind and the picture.
    static constexpr int kPast = 1 << 18;  // 5.4 s
    float* pastL_ = nullptr;
    float* pastR_ = nullptr;
    std::atomic<i64> pastAt_{0};
    int rewinding_ = 0, rewindLen_ = 0;
    double rewindPos_ = 0, rewindTo_ = 0;

    // Where we are, for the other thread (a sequence lock).
    struct Mark { double wall = 0, beat = 0; float bps = 2, speed = 1; bool on = false; i64 past = 0; };
    std::atomic<u32> seq_{0};
    Mark mark_;
};

void fft1024(const float* in, float* mag512);

}  // namespace rv::snd
