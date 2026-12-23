#pragma once
// RAVEFORM 2 as the player meets it: title, crate, play, choice, results; the clock that ties the simulation to what is heard;
// the hands on the glass; the voice of every event.
#include <cstddef>

#include "audio/engine.h"
#include "game/content.h"
#include "game/save.h"
#include "game/ui.h"
#include "game/view.h"

namespace rv {

enum class Screen : u8 { Title, Crate, Settings, Play, Pause, Result, Over };

class Game final : public Content {
public:
    ~Game() override;
    bool init(const Args& a, const Env& e, const ModelPack& m, const FontPack& f) override;
    void resize(const Env& e) override;
    void input(const Input& i) override;
    void frame(float dt, Picture& p) override;
    void mix(float* stereo, int frames) override { audio_.mix(stereo, frames); }
    void background(bool away) override;
    void latency(float s) override { latency_ = s, soundOn_ = true; }
    bool done() const override { return quit_; }
    int wantTier() override;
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
    void levelFor(sim::Phase ph);
    void finishRecord(bool won);
    sim::Setup setupFor(int rec, sim::Mode mode) const;
    void say(const char* text, const char* sub = nullptr, float hold = 1.6f, bool big = false);
    void hint(int bit, const char* text, float hold);
    sim::In hands();
    void playMusic(int rec, double fromBeat, int level, int side);
    void applyVolumes();
    void preview(int rec);
    void packBag(int rec);          // the cuts a set would have by then
    void giveCuts(const char* list);
    void fastForward(double beats, const char* phase);
    void openOn(const char* screen);
    void flow();

    // hud.cpp
    struct Button { float x, y, w, h; int id; bool round; };
    void drawUi(Picture& p, float dt);
    void uiTitle();
    void uiCrate();
    void uiSettings();
    void uiPlay();
    void uiPick();
    void uiPause();
    void uiResult();
    void uiOver();
    void uiSay();
    bool button(int id, float cx, float cy, float w, float h, const char* text, float size, int kind);  // draws and registers it
    void hot(int id, float cx, float cy, float w, float h, bool round = false);
    float press(int id) const { return pressed_ == id ? 1.0f : 0.0f; }
    void tap(int id);
    void slide(int id, float x);
    V4 ink(float a = 1) const;
    V4 paper(float a = 1) const;
    V4 accent(int i, float a = 1) const;
    void sleeve(int cut, float cx, float cy, float s, float turn, float alpha);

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
    MusicState m_;
    int lvl_ = 0;

    // The run.
    int rec_ = 0;
    sim::Mode mode_ = sim::Mode::Set;
    sim::Player atStart_[sim::kPlayers];
    int stageN_ = 0;               // afterhours
    i64 setScore_ = 0, recordFrom_ = 0;
    int cert_ = 0;
    bool newBest_ = false;

    // Rewind: the last seconds, whole, sixteen a second.
    static constexpr int kPast = 64;
    static constexpr size_t kState = offsetof(sim::World, ev);
    u8* past_ = nullptr;
    int pastN_ = 0, pastAt_ = 0;
    i64 pastTick_ = 0;
    float rewind_ = 0, rewindFrom_ = 0;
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

    // Words.
    char say_[64] = "", sub_[96] = "";
    float sayT_ = 0, sayHold_ = 0;
    bool sayBig_ = false, sayHuge_ = false;
    char hint_[96] = "";
    float hintT_ = 0;
    float crate_ = 0;              // the carousel's place
    int crateAt_ = 0, crateMid_ = 0, crateSide_ = 0, heardRec_ = -1, listenAt_ = 0;
    float crateWait_ = 0;
    float camT_ = 0;
    V3 camAt_, camEye_;
    float camZoom_ = 1, camLow_ = 0;
    float fade_ = 1;               // from black
    float pickIn_ = 0;
    int picked_ = -1;
    float scoreShown_ = 0;
    int hapticBeat_ = -1;
    int killsNow_ = 0;
    float dropGlow_ = 0;
    // Frame times: when a machine cannot keep up the picture gets lighter.
    float slowFrames_ = 0;
    int frames_ = 0;
    float skyLift_ = 0.4f, dust_ = 0;
    bool kicked_ = false;
    int flowAt_ = 0, flowFails_ = 0;
};

const char* certName(int c);
i64 certScore(int rec, int c);

}  // namespace rv
