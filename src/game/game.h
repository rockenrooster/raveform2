#pragma once
// RAVEFORM 2 as the player meets it: title, crate, play, choice, results; the clock that ties the simulation to what is heard;
// the hands on the glass; the voice of every event.
#include <cstddef>

#include "audio/engine.h"
#include "game/content.h"
#include "game/save.h"
#include "game/ui.h"
#include "game/view.h"
#include "net/link.h"

namespace rv {

enum class Screen : u8 { Title, Crate, Settings, Play, Pause, Result, Over, Booth };

class Game final : public Content {
public:
    ~Game() override;
    bool init(const Args& a, const Env& e, const ModelPack& m, const FontPack& f) override;
    void resize(const Env& e) override;
    void input(const Input& i) override;
    void frame(float dt, Picture& p) override;
    void mix(float* stereo, int frames) override { audio_.mix(stereo, frames); }
    void background(bool away) override;
    void latency(float s) override { latency_ = s, soundOn_ = true, audio_.live(true); }
    void display(float s) override { display_ = s; }
    float soundLoad() const override { return audio_.load(); }
    bool done() const override { return quit_; }
    int wantTier() override;
    void tooSlow() override;
    void report() override;
    double gliding() const override { return needleBeat_; }
    bool wantCalm() override { const bool c = calm_; calm_ = false; return c; }

private:
    // game.cpp
    void go(Screen s);
    void startRecord(int rec, sim::Mode mode, bool fresh, int side = 0);
    void stepWorld(float dt, DrawList& d);
    void events(DrawList& d);
    void event(const sim::Event& e);
    void hear(float dt);
    void camera(float dt, Picture& p);
    void songFrom();                  // the band goes on from where the world is: on its way up, in the drop, or in the groove
    void levelFor(sim::Phase ph);
    void finishRecord(bool won);
    sim::Setup setupFor(int rec, sim::Mode mode) const;
    void say(const char* text, const char* sub = nullptr, float hold = 1.6f, bool big = false);
    void hint(int bit, const char* t, float hold, bool now = false);  // one after the other; `now`: this one cannot wait
    sim::In hands();
    void playMusic(int rec, double fromBeat, int level, int side);
    void applyVolumes();
    void preview(int rec);
    void packBag(int rec);          // the cuts a set would have by then
    void giveCuts(const char* list);
    void fastForward(double beats, const char* phase);
    void openOn(const char* screen);
    void flow();

    // booth.cpp: two players
    struct StartWord {
        sim::Setup setup;
        sim::Player carry[2];
        i32 stage, fresh;
        double at;
    };
    sim::Player& mine() { return w_->p[me_]; }
    sim::Player& other() { return w_->p[me_ ^ 1]; }
    bool guest() const { return link_.state() == net::State::Together && !link_.isHost(); }
    void boothPump(float dt);
    void boothWord(const net::Word& w);
    void sendStart(int rec, bool fresh);
    void beginTogether();
    void stepTogether(float dt, DrawList& d);
    void followHost(double now);
    void leaveBooth(const char* why);
    void compare(int k);
    bool boothTap(int id);
    bool onScreen(V3 g, V2& px) const;
    V4 shownDanger() const;
    void uiBooth();
    void uiPartner();
    void openRecord(int rec, int side, const char* sub);
    void ahead(sim::Player& q) const;   // its own hands' steps still under way
    i64 marked() const { return w_->p[0].mark + (w_->players > 1 ? w_->p[1].mark : 0); }  // this record's, for the certification
    i64 total() const { return w_->p[0].score + (w_->players > 1 ? w_->p[1].score : 0); }

    // hud.cpp
    struct Button { float x, y, w, h; int id; bool round; };
    void drawUi(Picture& p, float dt);
    void uiTitle();
    void uiCrate();
    void uiSettings();
    void uiPlay();
    void uiTrio();
    int words(const char* t, float x, float y, float size, float wide, float step, V4 col, const TextOpt& o);  // broken where they fit; how many lines
    void uiPause();
    void uiResult();
    void uiOver();
    void uiSay();
    bool button(int id, float cx, float cy, float w, float h, const char* text, float size, int kind);  // draws and registers it
    void hot(int id, float cx, float cy, float w, float h, bool round = false);
    float press(int id) const { return pressed_ == id ? 1.0f : 0.0f; }
    void tap(int id);
    void slide(int id, float x);
    void glass(bool sky);
    V4 ink(float a = 1) const;
    V4 paper(float a = 1) const;
    V4 accent(int i, float a = 1) const;
    void sleeve(int cut, float cx, float cy, float s, float turn, float alpha);  // a cut's, or a mashup's (kMashAt + which)

    Args args_;
    Env env_;
    Save save_;
    snd::Engine audio_;
    Ui ui_;
    Stage stage_;
    Eye eye_;
    View view_;
    sim::World* w_ = nullptr;
    sim::Bot bot_;
    bool botPlays_ = false;
    Rng rng_{123};
    Screen screen_ = Screen::Title;
    Screen back_ = Screen::Title;
    float screenT_ = 0, time_ = 0;
    bool quit_ = false, calm_ = false;
    int wantTier_ = -1;

    // The clock.
    double clock_ = 0;             // the song's beat as it is heard
    double wall_ = 0;
    bool soundOn_ = false, rolling_ = false;
    float latency_ = 0.05f, speed_ = 1;
    float display_ = 0;               // seconds a picture takes to the glass: it shows what will be heard then
    int landed_ = 0;                  // of the crowd, this frame
    bool inTheMix() const;            // a flip now: on the beat, as the ear and the eye had it when the thumb came down?
    MusicState m_;
    int lvl_ = 0;

    // The run.
    int rec_ = 0;
    sim::Mode mode_ = sim::Mode::Set;
    sim::Player atStart_[sim::kPlayers];
    int stageN_ = 0;               // afterhours
    i64 setScore_ = 0;
    int cert_ = 0;
    bool newBest_ = false;

    // Rewind: the last seconds, whole, sixteen a second.
    static constexpr int kPast = 64;
    static constexpr size_t kState = offsetof(sim::World, ev);
    u8* past_ = nullptr;
    int pastN_ = 0, pastAt_ = 0;
    i64 pastTick_ = 0;
    float rewind_ = 0, rewindFrom_ = 0;
    double between_ = 0;              // beats from the state shown to the moment the rewind is at
    int rewindBack_ = 0;

    // Hands.
    struct Stick { bool on = false; i64 id = 0; V2 from, at; };
    Stick move_, aim_;
    bool flip_ = false, drop_ = false;
    int pick_ = -1;
    bool keys_[8] = {};
    V2 mouse_;
    bool mouseAim_ = false, mouseFire_ = false;
    V2 padMove_, padAim_;
    V2 drag_;
    bool dragging_ = false;
    float dragX_ = 0;
    int pressed_ = -1;
    i64 pressId_ = 0;
    Button hots_[48];
    int hotN_ = 0;
    int focus_ = 0;

    // Two players.
    net::Link link_;
    bool two_ = false;             // a record is being played together
    int me_ = 0;
    StartWord start_;
    bool startDue_ = false, pauseAsk_ = false, keypad_ = false;
    double resumeAt_ = 0, speedAt_ = 0;
    float stall_ = 0, speedNow_ = 1;
    bool braked_ = false, flipAhead_ = false;
    net::StepHash hash_[16], hisHash_[16];
    int toldCrate_ = -1;
    i64 botFlip_ = 0;
    int repairs_ = 0, stalls_ = 0, checks_ = 0;
    float longest_ = 0;  // frame since the last note
    double pumpAt_ = 0;
    double noteAt_ = 0, lagAt_ = 0;
    char code_[8] = "";
    net::State was_ = net::State::Off;

    // Words.
    char say_[64] = "", sub_[96] = "";
    float sayT_ = 0, sayHold_ = 0;
    bool sayBig_ = false, sayHuge_ = false;
    char hint_[96] = "";
    float hintT_ = 0;
    float signs_[2] = {-1e9f, 1e9f};  // the lowest and the highest edge of the signs over the rings, this frame
    bool hintWaits_ = false;
    float crate_ = 0;              // the carousel's place
    int glass_ = 0;  // the side the words on the glass are coloured for
    int crateAt_ = 0, crateMid_ = 0, crateSide_ = 0, heardRec_ = -1, listenAt_ = 0;
    float crateWait_ = 0;
    float camT_ = 0;
    V3 camAt_, camEye_;
    float camZoom_ = 1, camLow_ = 0;
    float fade_ = 1;               // from black
    double bossBeat_ = -99;           // the last hit on a headliner that was heard
    struct Heard { double beat = -99; int n = 0; };
    Heard heard_[snd::kShots];          // each effect: the moment it last sounded, how many times on it
    // The swarm bursts by the dozen: one note on each thirty-second, up and down the song's scale.
    int dusted_ = 0, dustRun_ = 0;
    double dustBeat_ = -99;
    float dustPan_ = 0, dustBed_ = 0;
    float songAgain_ = 0;             // after a jump in time: seconds until the band is told again where it is
    int partLv_ = 0;                  // how much of the band this part has now
    double thump_[4] = {-99, -99, -99, -99};  // the last low thump: their blast, ours, an enemy that lands, a headliner's step
    double tickBeat_ = -99;           // the last tick of the needle
    double needleBeat_ = 0;           // where the picture's needle stands
    bool deep_ = false;               // SLOW JAM: the song is muffled
    float slowFor_ = 0;               // seconds of slow motion left
    double lootBeat_ = -99;           // notes gathered in a row climb the scale
    int lootRun_ = 0;
    float xpShown_ = 0;
    double scoreShown_ = 0, chainShown_ = 0;
    float chainPop_ = 0;
    int hapticBeat_ = -1;
    int killsNow_ = 0, killRun_ = 0;  // this frame; one after the other without a pause
    double killBeat_ = -99;
    float killHeat_ = 0;              // how thick they come
    float dropGlow_ = 0;
    float skyLift_ = 0.4f, dust_ = 0;
    bool kicked_ = false;
    int flowAt_ = 0, flowFails_ = 0, partyBeat_ = -1;
};

const char* certName(int c);
i64 certScore(int rec, int c);

}  // namespace rv
