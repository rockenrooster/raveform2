// The ten records. Each is one tune with two arrangements: side A for the night, side B for the day; what is marked "drop"
// joins when both play at once. All melodies are written for this game.
#include <deque>

#include "audio/patches.h"
#include "audio/song.h"

namespace rv::snd {

using namespace lib;

namespace {

constexpr int A = 0, B = 1, AB = 2;
const char* const kFour = "x...x...x...x...";
const char* const kOff = "..x...x...x...x.";
const char* const kTwoFour = "....x.......x...";
const char* const kHold = "x---------------";

struct Fx { float hall = 0, room = 0, echo = 0, duck = 0, chorus = 0, pan = 0; };

struct Writer {
    Song s;
    Writer(const char* title, float bpm, int key, std::initializer_list<int> scale, float swing, std::initializer_list<const char*> chords, const char* hook) {
        s.title = title, s.bpm = bpm, s.key = key, s.swing = swing, s.hook = hook;
        int i = 0;
        for (int v : scale) s.scale[i++] = v;
        for (const char* c : chords) s.chords.push_back(parseChord(c));
    }
    Part& drum(const char* name, Role r, int side, int lo, int hi, int shot, const char* pat, float db = 0, Fx f = {}) {
        Part p;
        p.name = name, p.role = r, p.side = side, p.lo = lo, p.hi = hi, p.shot = shot, p.read = Read::Drum, p.pat = pat, p.db = db;
        p.hall = f.hall, p.room = f.room, p.echo = f.echo, p.duck = f.duck, p.chorus = f.chorus, p.pan = f.pan;
        s.parts.push_back(p);
        return s.parts.back();
    }
    Part& play(const char* name, Role r, int side, int lo, int hi, Read rd, const Patch& patch, int oct, const char* pat, float db = 0, Fx f = {}) {
        Part p;
        p.name = name, p.role = r, p.side = side, p.lo = lo, p.hi = hi, p.read = rd, p.patch = patch, p.oct = oct, p.pat = pat, p.db = db;
        p.hall = f.hall, p.room = f.room, p.echo = f.echo, p.duck = f.duck, p.chorus = f.chorus, p.pan = f.pan;
        s.parts.push_back(p);
        return s.parts.back();
    }
    // The ship's two instruments: soft, always notes of the chord.
    void guns(const Patch& a, const char* pa, int oa, const Patch& b, const char* pb, int ob) {
        play("gun a", Role::Gun, A, 0, 4, Read::ChordTone, a, oa, pa, 0, {0.20f, 0.08f, 0.30f, 0.20f, 0, 0});
        play("gun b", Role::Gun, B, 0, 4, Read::ChordTone, b, ob, pb, 0, {0.18f, 0.16f, 0.20f, 0.20f, 0, 0});
    }
    // What every drop gets: a wide, warm wall of chords and the tune over it.
    void drop(const char* chordPat, float cut, int octChord, int octLead, float leadDb = 0) {
        Part& c = play("drop chords", Role::Chord, AB, 4, 4, Read::Stab, silk(cut), octChord, chordPat, 2.0f, {0.26f, 0, 0.10f, 0.60f, 0.25f, 0});
        c.notes = 6;
        play("drop lead", Role::Lead, AB, 4, 4, Read::Scale, bigLead(2300), octLead, s.hook, 1.0f + leadDb, {0.30f, 0, 0.24f, 0.25f, 0.2f, 0});
        drum("drop ride", Role::Hat, AB, 4, 4, Ride, "x...x...x...x...", -1, {0, 0.1f, 0, 0.2f, 0, 0.25f});
        drum("drop clap", Role::Snare, AB, 4, 4, Clap, kTwoFour, 0, {0.14f, 0.2f});
        band();
    }
    // The player's own band: soft voices with a place each in the picture, so that all of them together still make one song.
    void band() {
        auto add = [&](int id, Part& p) { p.riff = id, p.lo = 1, p.hi = 4, p.side = kRiff[id].side; };
        add(RiffHats, drum("riff hats", Role::Hat, AB, 1, 4, Shaker, kRiff[RiffHats].pat[0], 3, {0, 0.05f, 0, 0, 0, 0.45f}));
        Patch stab = silk(1500);
        stab.uni = 4;  // (the drop's own chords have seven saws a note; these stand behind them)
        add(RiffStab, play("riff stab", Role::Chord, A, 1, 4, Read::Stab, stab, 1, kRiff[RiffStab].pat[0], 0, {0.30f, 0, 0.35f, 0.15f, 0.3f}));
        add(RiffRun, play("riff run", Role::Arp, B, 1, 4, Read::ChordTone, harp(1.0f, 0.5f), 1, kRiff[RiffRun].pat[0], 0, {0.30f, 0, 0.25f, 0.1f, 0, -0.35f}));
        add(RiffTom, drum("riff tom", Role::Perc, B, 1, 4, TomL, kRiff[RiffTom].pat[0], 12, {0.30f, 0.15f, 0, 0, 0, 0}));
        // SIDECHAIN is the big kick drum itself, on the steps this song has it: the song alone only hints at them (Engine::kickNow_).
        for (int sd = 0; sd < 2; ++sd) {
            const Part* k = nullptr;
            for (const Part& p : s.parts)
                if (p.role == Role::Kick && p.riff < 0 && p.side == sd && !k) k = &p;
            if (!k) continue;
            static std::deque<std::string> kept;  // (a part only points to its pattern)
            const char* lv[3];
            std::vector<Step> st;
            readPattern(k->pat, true, st);
            const int len = patternSteps(k->pat), shot = k->shot;
            for (int l = 0; l < 3; ++l) {
                std::string t(33, '.');
                t[16] = '|';
                for (int n = 0; n < 32; ++n)
                    if (riffAt(RiffPump, l + 1, n) == 'o') t[size_t(n + (n >= 16))] = 'o';
                for (const Step& x : st)
                    for (int n = x.at; n < 32; n += len) t[size_t(n + (n >= 16))] = l == 2 ? 'X' : 'x';
                kept.push_back(t);
                lv[l] = kept.back().c_str();
            }
            Part& p = drum(sd ? "riff kick b" : "riff kick a", Role::Kick, sd, 1, 4, shot, lv[0]);
            p.riff = RiffPump, p.more[0] = lv[1], p.more[1] = lv[2], p.drop = sd == 0;
        }
        add(RiffSplash, drum("riff splash", Role::Hat, B, 1, 4, Ride, kRiff[RiffSplash].pat[0], 5, {0.20f, 0.10f, 0, 0, 0, -0.4f}));
        add(RiffSub, play("riff sub", Role::Bass, AB, 1, 4, Read::Root, roundBass(170), -1, kRiff[RiffSub].pat[0], -4, {0, 0, 0, 0.55f}));
        add(RiffZap, play("riff zap", Role::Arp, AB, 1, 4, Read::ChordTone, bell(3, 0.9f, 0.4f), 2, kRiff[RiffZap].pat[0], -3, {0.35f, 0, 0.40f, 0, 0, 0.35f}));
        add(RiffCrowd, drum("riff crowd", Role::Perc, AB, 1, 4, Hey, kRiff[RiffCrowd].pat[0], 4, {0.25f, 0.2f, 0, 0, 0, 0}));
        add(RiffRoll, drum("riff roll", Role::Perc, AB, 1, 4, Bongo, kRiff[RiffRoll].pat[0], 5, {0.06f, 0.25f, 0, 0, 0, -0.45f}));
        Patch warm = choir(3, 0);
        warm.a = 0.25f, warm.r = 0.9f;
        Part& w = play("riff warm", Role::Pad, AB, 1, 4, Read::ChordTone, warm, 0, kRiff[RiffWarm].pat[0], 2, {0.45f, 0, 0.15f, 0.25f, 0.5f});
        add(RiffWarm, w);
        add(RiffClap, drum("riff clap", Role::Snare, AB, 1, 4, ClapBig, kRiff[RiffClap].pat[0], -3, {0.22f, 0.3f, 0, 0, 0, 0.1f}));
    }
};

// Every song keeps the promises of the first game's set, which its owner approved by ear: a tune that is there from the first bar (a bell
// hums it in the breaks and the opening, a voice takes it over in the groove), a line of chord notes running under it, chords that hold
// hands, a bass that carries without growling, drums that keep time and stay behind. tools/pleasant.py measures the balance.

Song firstPress() {
    const char* hook = "5..5..4...3.4...|5..4..2.....2.3.|7..7..5...4.5...|3..1..1---..2.3.|5..5..4...3.4...|5..7..^1---..7.5.|^1..7..5...3.4...|5-------....4.3.";
    Writer w("FIRST PRESS", 110, 57, {0, 2, 3, 5, 7, 8, 10}, 0.04f, {"Fmaj7", "G6", "Em7", "Am7", "Fmaj7", "G6", "Am7", "Cadd9"}, hook);
    // A: melodic techno, after midnight.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDeep, kFour);
    w.drum("a clap", Role::Snare, A, 2, 3, Clap, kTwoFour, -1, {0.12f, 0.25f}).drop = false;
    w.drum("a off", Role::Hat, A, 1, 3, HatO, kOff, 0, {0, 0.08f, 0, 0.1f, 0, 0.12f});
    w.drum("a hats", Role::Hat, A, 2, 3, HatC, "o.xoo.xoo.xoo.xo", -1, {0, 0.05f, 0, 0, 0, -0.25f});
    w.drum("a rim", Role::Perc, A, 3, 3, Rim, "...x..x....x..x.|...x..x..x....x.", -1, {0.14f, 0, 0.35f, 0, 0, 0.35f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, roundBass(300), 0, "..1...1...1...1.|..1...1...1..18.", 0, {0, 0, 0, 0.45f});
    w.play("a arp", Role::Arp, A, 0, 3, Read::ChordTone, singArp(620, 2.6f, 0.15f), 1, "1235323212354323", 0, {0.22f, 0, 0.30f, 0.22f, 0, 0.15f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(760, 0.5f), 0, kHold, 1, {0.40f, 0, 0, 0.45f, 0.4f});
    w.play("a stab", Role::Chord, A, 2, 3, Read::Stab, stab(1100, 1.6f), 0, "...x..x....x..x.", -1, {0.26f, 0, 0.45f, 0.25f, 0, -0.15f});
    w.play("a lead", Role::Lead, A, 2, 3, Read::Scale, warmLead(1300), 1, hook, 0, {0.32f, 0, 0.32f, 0.18f, 0.15f});
    w.play("a hum", Role::Lead, A, 0, 1, Read::Scale, bell(3, 2.4f, 0.35f), 1, hook, -2, {0.50f, 0, 0.32f}).drop = false;
    // B: piano house, sunrise.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour).drop = false;
    w.drum("b clap", Role::Snare, B, 1, 3, Clap, kTwoFour, -1, {0.08f, 0.25f});
    w.drum("b open", Role::Hat, B, 2, 3, HatO, kOff, 0, {0, 0.05f, 0, 0.1f, 0, 0.1f}).drop = false;
    w.drum("b shaker", Role::Hat, B, 1, 3, Shaker, "xoXoxoXoxoXoxoXo", 0, {0, 0, 0, 0, 0, -0.35f});
    w.drum("b conga", Role::Perc, B, 2, 3, Conga, "..x..x....x..xo.|..x..x..o.x..x.x", 0, {0, 0.25f, 0, 0, 0, 0.3f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, organBass(), 0, "1..1..1.8..1..5.|1..1..1.8..5.78.", 2.5f, {0, 0, 0, 0.3f}).drop = false;
    w.play("b piano", Role::Chord, B, 1, 3, Read::Stab, piano(0.46f), 0, "x-.x-.x-..x-.x-.|x-.x-.x-.x-.x-x.", 2, {0.16f, 0.22f, 0, 0.15f}).notes = 5;
    w.play("b fingers", Role::Arp, B, 0, 3, Read::ChordTone, piano(0.38f), 1, "1-2-3-5-3-2-4-3-|1-3-4-5-6-5-4-3-", 0, {0.36f, 0.1f, 0.12f});
    w.play("b strings", Role::Pad, B, 0, 3, Read::Stab, strings(1800), 0, kHold, 1, {0.35f, 0, 0, 0.3f, 0.3f});
    w.play("b vox", Role::Lead, B, 2, 3, Read::Scale, voxChop(4.4f, 5.0f), 1, hook, 0, {0.34f, 0, 0.28f, 0.1f, 0.2f});
    w.play("b hum", Role::Lead, B, 0, 1, Read::Scale, bell(1, 1.4f, 0.45f), 1, hook, -1, {0.4f, 0, 0.25f}).drop = false;
    w.guns(fmPluck(0.22f, 0.12f, 2), "1.4.2.5.3.6.4.5.", 1, bell(1, 0.8f, 0.45f), "1.3.5.4.2.6.5.3.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x.x.xx.", 2100, 0, 1);
    return w.s;
}

Song warped() {
    const char* hook = "5--.3.4.5---..3.|3--.1.3.6---..5.|5--.3.5.7---..5.|4--.2.4.7---..4.|^1--.7.5.3---..4.|6--.5.3.1---..3.|4--.6.^1.6---..5.|7-----4-2---..4.";
    Writer w("WARPED", 114, 53, {0, 2, 3, 5, 7, 8, 10}, 0.06f, {"Fm7", "Dbmaj7", "Ab", "Eb", "Fm7", "Dbmaj7", "Bbm7", "Eb"}, hook);
    // A: molten gold: slow heat, a running line that keeps turning.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDeep, kFour);
    w.drum("a clap", Role::Snare, A, 2, 3, Clap, kTwoFour, -1, {0.10f, 0.2f}).drop = false;
    w.drum("a open", Role::Hat, A, 1, 3, HatO, kOff, 0, {0, 0, 0, 0.1f});
    w.drum("a hats", Role::Hat, A, 2, 3, HatC, "x.xox.xox.xox.xo", -1, {0, 0, 0, 0, 0, 0.3f});
    w.drum("a conga", Role::Perc, A, 2, 3, Conga, "x..x..x...x.x...|x..x..x..x..x.x.", -1, {0, 0.25f, 0.1f, 0, 0, -0.4f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, [] { Patch p = roundBass(340); p.res = 0.28f, p.lfoBeats = 32, p.lfoCut = 0.8f; return p; }(), 0, "1.18..1.1.18..7.|1.18..1.1.18.17.", 0, {0.03f, 0, 0.06f, 0.4f});
    w.play("a arp", Role::Arp, A, 0, 3, Read::ChordTone, singArp(700, 2.4f, 0.14f), 1, "1231231231253212", 0, {0.22f, 0, 0.30f, 0.22f, 0, 0.2f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(680, 0.8f), 0, kHold, 1, {0.4f, 0, 0, 0.45f, 0.5f});
    w.play("a chords", Role::Chord, A, 2, 3, Read::Stab, silk(1200), 0, "x--x--x---x--x--", -1, {0.26f, 0, 0.12f, 0.45f, 0.2f});
    w.play("a lead", Role::Lead, A, 2, 3, Read::Scale, warmLead(1400), 1, hook, 0, {0.32f, 0, 0.30f, 0.18f, 0.15f});
    w.play("a hum", Role::Lead, A, 0, 1, Read::Scale, rhodes(), 1, hook, 0, {0.45f, 0, 0.35f, 0, 0.3f}).drop = false;
    // B: a caravan at noon.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, "x...x...x...x...").drop = false;
    w.drum("b rim", Role::Snare, B, 1, 3, Rim, "....x..o....x...|....x..o..o.x..o", -4, {0, 0.3f, 0.1f, 0, 0, 0.1f});
    w.drum("b shaker", Role::Hat, B, 1, 3, Shaker, "oxXooxXooxXooxXo", 0, {0, 0, 0, 0, 0, -0.3f});
    w.drum("b dum", Role::Perc, B, 2, 3, TomL, "x..x....x.......|x..x....x..x....", 0, {0.1f, 0.25f, 0, 0, 0, -0.15f});
    w.drum("b tek", Role::Perc, B, 1, 3, Bongo, "..xo.xo..xo.xoxo|..xo.xo..xo.xox.", -3, {0, 0.3f, 0, 0, 0, 0.35f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, organBass(), 0, "1..1....1..1.8..|1..1....5..7.8..", 0, {0, 0, 0, 0.3f}).drop = false;
    w.play("b oud", Role::Lead, B, 1, 3, Read::Scale, harp(1.6f, 0.48f), 1, hook, 1, {0.20f, 0.25f, 0.20f});
    w.play("b flute", Role::Lead, B, 3, 3, Read::Scale, flute(), 1, hook, -3, {0.42f, 0, 0.25f, 0, 0, 0.25f});
    w.play("b santur", Role::Arp, B, 1, 3, Read::ChordTone, bell(1, 1.0f, 0.45f), 1, "1.2.3.5.3.2.4.3.|1.2.3.5.6.5.4.2.", 0, {0.24f, 0.1f, 0.22f, 0, 0, -0.3f});
    w.play("b guitar", Role::Chord, B, 2, 3, Read::Stab, harp(0.9f, 0.42f), 0, "..x..x....x..x..|..x..x..x...x.x.", 0, {0.08f, 0.25f, 0.05f, 0.1f, 0.2f, -0.2f}).notes = 4;
    w.play("b strings", Role::Pad, B, 0, 3, Read::Stab, strings(1600), 0, kHold, 1, {0.35f, 0, 0, 0.3f, 0.3f});
    w.play("b hum", Role::Lead, B, 0, 0, Read::Scale, harp(2.4f, 0.5f), 1, hook, 1, {0.45f, 0.1f, 0.25f}).drop = false;
    w.guns(singArp(760, 2.2f, 0.12f), "1.3.2.4.3.5.4.2.", 1, bell(1, 0.8f, 0.45f), "1.4.3.2.5.4.3.6.", 1);
    w.drop("x..x..x...x..x..|x..x..x...x.x.x.", 1900, 0, 1);
    return w.s;
}

Song deepCut() {
    const char* hook = "5-----3-....1.3.|4-----2-....1.2.|3-----5-....7-5-|5-------....4.3.|^1-----7-....5-3-|6-----4-....2-4-|5-----3-....2-3-|2-----1-_7---....";
    Writer w("DEEP CUT", 118, 50, {0, 2, 3, 5, 7, 9, 10}, 0.10f, {"Dm9", "G6", "Fmaj7", "Am7", "Dm9", "G6", "Fmaj7", "Cadd9"}, hook);
    // A: far below, where the light is slow.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDeep, kFour, -1.5f, {0.03f});
    w.drum("a clap", Role::Snare, A, 2, 3, Clap, "............x...", -2, {0.35f, 0.1f, 0.3f});
    w.drum("a hats", Role::Hat, A, 1, 3, HatC, "..x...x...x...xo", 0, {0.05f, 0, 0.1f, 0, 0, 0.2f});
    w.drum("a tick", Role::Perc, A, 2, 3, Wood, "...x.......x....|...x..x......x..", -2, {0.3f, 0, 0.5f, 0, 0, -0.4f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, subBass(480), 0, "1--...1-..1.....|1--...1-..5-..7-", -2, {0, 0, 0, 0.4f});
    w.play("a dub", Role::Chord, A, 1, 3, Read::Stab, stab(1300, 2.0f), 0, "...x......x.....|...x..x...x.....", 1, {0.35f, 0, 0.70f, 0.25f, 0.2f});
    w.play("a keys", Role::Chord, A, 0, 3, Read::Stab, rhodes(), 0, "x-------x-------", 0, {0.35f, 0, 0.15f, 0.25f, 0.5f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(620, 1.2f), 0, kHold, 1, {0.5f, 0, 0, 0.4f, 0.6f});
    w.play("a drops", Role::Arp, A, 0, 3, Read::ChordTone, singArp(680, 2.3f, 0.20f), 1, "1.2.3.5.4.3.2.3.|1.3.5.4.3.2.3.2.", 0, {0.35f, 0, 0.40f, 0.2f, 0.2f, 0.3f});
    w.play("a whale", Role::Lead, A, 1, 3, Read::Scale, [] { Patch p = warmLead(1200); p.mix2 = 0.5f, p.glide = 0.12f, p.a = 0.06f, p.r = 0.5f, p.lfoPitch = 0.2f; return p; }(), 1, hook, 0, {0.50f, 0, 0.32f, 0.15f, 0.3f});
    w.play("a hum", Role::Lead, A, 0, 0, Read::Scale, bell(3, 3.0f, 0.3f), 1, hook, -1, {0.6f, 0, 0.4f}).drop = false;
    // B: an island, late morning.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour, -1).drop = false;
    w.drum("b snap", Role::Snare, B, 1, 3, Rim, "....x.......x...", 0, {0.1f, 0.3f});
    w.drum("b shaker", Role::Hat, B, 1, 3, Shaker, "x.Xox.Xox.Xox.Xo", 0, {0, 0, 0, 0, 0, 0.3f});
    w.drum("b conga", Role::Perc, B, 1, 3, Conga, "x..o..xx..x.o.x.|x..o..xx..x.x.x.", 0, {0, 0.25f, 0, 0, 0, -0.35f});
    w.drum("b bongo", Role::Perc, B, 3, 3, Bongo, "..x..x....x..x..|..x..x....x..xo.", -1, {0, 0.25f, 0, 0, 0, 0.4f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, organBass(), 0, "1-.1..5.1-.1..8.|1-.1..5.1-.7..5.", 0, {0, 0, 0, 0.3f}).drop = false;
    w.play("b pan", Role::Lead, B, 1, 3, Read::Scale, bell(4, 1.5f, 0.45f), 1, hook, 1, {0.28f, 0.15f, 0.25f});
    w.play("b marimba", Role::Arp, B, 1, 3, Read::ChordTone, bell(1, 0.9f, 0.45f), 1, "1.3.2.4.3.5.4.3.|1.3.2.4.5.4.3.2.", 0, {0.20f, 0.2f, 0.15f, 0, 0, 0.35f});
    w.play("b guitar", Role::Chord, B, 1, 3, Read::Stab, harp(1.0f, 0.55f), 0, "..x..x.x..x..x..|..x..x.x..x.x.x.", 0, {0.10f, 0.3f, 0, 0.1f, 0.3f, -0.3f});
    w.play("b rhodes", Role::Pad, B, 0, 3, Read::Stab, rhodes(), 0, "x-------x-------", 3, {0.28f, 0, 0, 0.2f, 0.5f});
    w.play("b hum", Role::Lead, B, 0, 0, Read::Scale, bell(4, 2.2f, 0.40f), 1, hook, 0, {0.45f, 0, 0.3f}).drop = false;
    w.guns(fmPluck(0.18f, 0.18f, 2), "1.3.5.4.2.4.6.5.", 1, bell(4, 0.7f, 0.45f), "1.2.4.3.5.4.6.4.", 1);
    w.drop("x..x..x...x..x..|x..x..x...x.x.x.", 1700, 0, 1);
    return w.s;
}

Song lockedGroove() {
    const char* hook = "1..3..5.3..5..3.|1..3..6.3..6..5.|3..5..7.5..7..5.|2..4..7.4..7..6.|5..7..^1.7..5..3.|6..5..3.5..6..5.|4..6..^1.6..4..3.|5---4---2---....";
    Writer w("LOCKED GROOVE", 122, 52, {0, 2, 3, 5, 7, 8, 10}, 0, {"Em7", "Cmaj7", "G", "D", "Em7", "Cmaj7", "Am7", "Bm7"}, hook);
    // A: the night shift: everything turns, nothing shouts.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDeep, kFour);
    w.drum("a clap", Role::Snare, A, 2, 3, Clap, kTwoFour, -1, {0.08f, 0.25f}).drop = false;
    w.drum("a hats", Role::Hat, A, 1, 3, HatC, "..x...x...x...x.", 0, {0, 0, 0, 0, 0, -0.2f});
    w.drum("a sixteenths", Role::Hat, A, 2, 3, HatC, "xoxoxoxoxoxoxoxo", -3, {0, 0.05f, 0, 0, 0, 0.25f}).drop = false;
    w.drum("a toms", Role::Perc, A, 3, 3, TomM, "...x..x...x..x..", -2, {0.05f, 0.25f, 0, 0, 0, -0.3f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, roundBass(320), 0, "..11..11..11..11|..11..11..11..18", 0, {0, 0, 0, 0.5f});
    w.play("a arp", Role::Arp, A, 0, 3, Read::ChordTone, singArp(680, 2.5f, 0.13f), 1, "1525352515254535", 0, {0.22f, 0, 0.28f, 0.22f, 0, 0.2f});
    w.play("a strings", Role::Pad, A, 0, 3, Read::Stab, strings(1500), 0, kHold, 1, {0.40f, 0, 0, 0.40f, 0.4f});
    w.play("a chords", Role::Chord, A, 2, 3, Read::Stab, silk(1300), 0, "x..x..x..x..x.x.", -1, {0.24f, 0, 0.12f, 0.45f, 0.2f});
    w.play("a lead", Role::Lead, A, 2, 3, Read::Scale, warmLead(1500), 1, hook, 0, {0.28f, 0, 0.28f, 0.18f, 0.1f});
    w.play("a hum", Role::Lead, A, 0, 1, Read::Scale, bell(3, 1.8f, 0.35f), 1, hook, -2, {0.45f, 0, 0.32f}).drop = false;
    // B: the blueprint: wood and glass.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour, -1).drop = false;
    w.drum("b snap", Role::Snare, B, 1, 3, Rim, "....x.......x...|....x.......x.o.", 0, {0, 0.35f});
    w.drum("b tick", Role::Hat, B, 1, 3, Tick2, "x.xox.xox.xox.xo", 0, {0, 0.05f, 0, 0, 0, 0.45f});
    w.drum("b hat", Role::Hat, B, 2, 3, HatC, kOff, -1, {0, 0.1f, 0, 0, 0, -0.2f});
    w.drum("b wood", Role::Perc, B, 2, 3, Wood, "x..x...x..x.x...", -2, {0.12f, 0.1f, 0.12f, 0, 0, 0.3f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(480), 0, "1.....1..1....1.|1.....1..1..5.7.", 0, {0, 0, 0, 0.4f}).drop = false;
    w.play("b glass", Role::Lead, B, 1, 3, Read::Scale, bell(3, 1.3f, 0.42f), 1, hook, 0, {0.30f, 0.1f, 0.25f});
    w.play("b kalimba", Role::Arp, B, 1, 3, Read::ChordTone, bell(1, 0.9f, 0.45f), 1, "1.3.2.5.3.1.4.2.|1.3.2.5.4.3.2.3.", 0, {0.20f, 0.1f, 0.25f, 0, 0, -0.35f});
    w.play("b keys", Role::Chord, B, 1, 3, Read::Stab, rhodes(), 0, "x--x--x---x-x---", 1, {0.15f, 0.2f, 0.08f, 0.15f, 0.4f});
    w.play("b air", Role::Pad, B, 0, 3, Read::Stab, glassPad(), 0, kHold, 1, {0.4f, 0, 0, 0.3f, 0.4f});
    w.play("b hum", Role::Lead, B, 0, 0, Read::Scale, bell(1, 1.8f, 0.42f), 1, hook, 0, {0.5f, 0, 0.35f}).drop = false;
    w.guns(singArp(820, 2.0f, 0.10f), "1.2.3.2.5.3.4.2.", 1, bell(1, 0.7f, 0.5f), "1.5.2.6.3.5.4.3.", 1);
    w.drop("x..x..x..x..x.x.", 2100, 0, 1);
    return w.s;
}

Song whiteLabel() {
    const char* hook = "5--.5.7.5--.3.4.|5--.5.4.3--.1.3.|4--.4.5.4--.2.3.|4--.3.2.1--.3.5.|^1--.^1.7.5--.3.5.|6--.6.5.4--.3.4.|5--.5.6.5--.4.2.|2--.4--.5-.#7----";
    Writer w("WHITE LABEL", 126, 55, {0, 2, 3, 5, 7, 8, 10}, 0.08f, {"Gm7", "C7", "Fmaj7", "Bbmaj7", "Ebmaj7", "Cm7", "D7sus4", "D7"}, hook);
    // A: the ballroom, lights low.
    w.drum("a kick", Role::Kick, A, 1, 3, KickHouse, kFour);
    w.drum("a snare", Role::Snare, A, 1, 3, SnareFat, kTwoFour, -3, {0.06f, 0.25f}).drop = false;
    w.drum("a open", Role::Hat, A, 1, 3, HatO, kOff, 0.5f, {0, 0.05f, 0, 0.1f, 0, 0.15f});
    w.drum("a hats", Role::Hat, A, 2, 3, HatC, "x.xox.xox.xox.xx", -1, {0, 0.05f, 0, 0, 0, -0.2f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, roundBass(420), 0, "1.8.1.8.1.8.1.8.|1.8.1.8.1.8.5.7.", 0, {0, 0, 0, 0.3f});
    w.play("a keys", Role::Chord, A, 1, 3, Read::Stab, rhodes(), 0, "x-.x..x-..x..x..", 1, {0.12f, 0.2f, 0.08f, 0.15f, 0.4f, -0.2f});
    w.play("a clav", Role::Chord, A, 3, 3, Read::Stab, [] { Patch p = clav(); p.bright = 0.6f; return p; }(), 0, "..xx..x..xx..x..|..xx..x..xx.x.x.", -3, {0, 0.25f, 0.12f, 0.1f, 0.2f, -0.35f}).notes = 3;
    w.play("a strings", Role::Pad, A, 0, 3, Read::Stab, strings(2000), 1, "x-----------x---", 1, {0.34f, 0, 0, 0.25f, 0.4f});
    w.play("a arp", Role::Arp, A, 0, 3, Read::ChordTone, singArp(700, 2.4f, 0.12f), 1, "1.2.3.4.5.4.3.2.|1.2.3.5.6.5.3.2.", 0, {0.18f, 0, 0.30f, 0.25f, 0, 0.3f});
    w.play("a lead", Role::Lead, A, 2, 3, Read::Scale, warmLead(1500), 1, hook, 0, {0.28f, 0.1f, 0.22f, 0.12f, 0.1f});
    w.play("a hum", Role::Lead, A, 0, 1, Read::Scale, rhodes(), 1, hook, 0, {0.4f, 0, 0.25f, 0, 0.4f}).drop = false;
    // B: a rooftop, afternoon.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour).drop = false;
    w.drum("b clap", Role::Snare, B, 1, 3, Clap, kTwoFour, -2, {0.05f, 0.25f});
    w.drum("b hats", Role::Hat, B, 1, 3, HatC, "o.x.o.x.o.x.o.xo", -2, {0, 0, 0, 0.15f, 0, 0.15f}).drop = false;
    w.drum("b shaker", Role::Hat, B, 2, 3, Shaker, "xoXoxoXoxoXoxoXo", -1, {0, 0, 0, 0, 0, -0.4f});
    w.drum("b conga", Role::Perc, B, 2, 3, Conga, "x..x..o.x..x.ox.", 0, {0, 0.25f, 0, 0, 0, 0.4f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, roundBass(520), 0, "1..1.8.1..1.78..|1..1.8.1..5.7.8.", 0, {0, 0.04f, 0, 0.25f}).drop = false;
    w.play("b loop", Role::Chord, B, 1, 3, Read::Stab, [] { Patch p = silk(1000); p.lfoBeats = 16, p.lfoCut = 1.0f; return p; }(), 0, "x--.x--.x-.x--..|x--.x--.x-.x-.x.", 0, {0.12f, 0.1f, 0, 0.50f, 0.5f}).notes = 5;
    w.play("b keys", Role::Pad, B, 0, 3, Read::Stab, rhodes(), 0, "x-------x-------", 3, {0.25f, 0, 0, 0.3f, 0.5f});
    w.play("b vox", Role::Lead, B, 2, 3, Read::Scale, voxChop(0, 0.6f, 0.08f), 1, hook, 0, {0.30f, 0, 0.25f, 0.12f, 0.3f});
    w.play("b guitar", Role::Arp, B, 1, 3, Read::ChordTone, harp(1.1f, 0.36f), 1, "1.2.3.5.3.2.4.3.", 0, {0.12f, 0.2f, 0.15f, 0.1f, 0.2f, -0.35f});
    w.play("b hum", Role::Lead, B, 0, 1, Read::Scale, bell(1, 1.4f, 0.45f), 1, hook, 0, {0.4f, 0, 0.25f}).drop = false;
    w.guns(fmPluck(0.20f, 0.12f, 2), "1.3.4.3.5.4.3.2.", 1, bell(1, 0.7f, 0.5f), "1.4.3.5.2.6.4.5.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x..xxx.", 2100, 0, 1);
    return w.s;
}

Song dubplate() {
    const char* hook = "5---..3-5---..3-|3---..1-3---....|5---..3-5---..7-|4-------2-------|^1---..7-5---..3-|4---..6-^1---..6-|5---..3-1---..3-|2-------4---2---";
    Writer w("DUBPLATE", 132, 48, {0, 2, 3, 5, 7, 8, 10}, 0.10f, {"Cm7", "Abmaj7", "Eb", "Bb", "Cm7", "Fm7", "Abmaj7", "Bb"}, hook);
    // A: half time, warm air, a voice across the water.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDeep, "x.........x.....|x..x......x.....", 0);
    w.drum("a snare", Role::Snare, A, 1, 3, SnareFat, "........X.......", -1, {0.16f, 0.3f});
    w.drum("a hats", Role::Hat, A, 1, 3, HatC, "x.x.x.xox.x.x.x.|x.x.x.x.x.x.x.xo", -1, {0, 0.05f, 0, 0, 0, 0.25f});
    w.drum("a rim", Role::Perc, A, 2, 3, Rim, "...x..x....x..x.|...x.x.....x...x", -2, {0.18f, 0, 0.35f, 0, 0, -0.4f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, swayBass(2, 320), 0, "1-------..1-1---|1-----8-..5-1---", -2, {0.02f, 0.03f, 0, 0.35f});
    w.play("a keys", Role::Chord, A, 0, 3, Read::Stab, rhodes(), 0, "x-----x---x-----", 1, {0.28f, 0, 0.10f, 0.2f, 0.5f});
    w.play("a skank", Role::Chord, A, 2, 3, Read::Stab, stab(1300, 1.6f), 0, "....x.......x...|....x..x....x...", -1, {0.22f, 0, 0.50f, 0.1f, 0, 0.2f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(700, 0.8f), 0, kHold, 1, {0.45f, 0, 0, 0.3f, 0.5f});
    w.play("a rain", Role::Arp, A, 0, 3, Read::ChordTone, singArp(740, 2.4f, 0.17f), 1, "1.2.3.5.3.2.3.5.|1.2.3.5.6.5.3.2.", 0, {0.32f, 0, 0.35f, 0.15f, 0.1f, 0.25f});
    w.play("a voice", Role::Lead, A, 1, 3, Read::Scale, [] { Patch p = choir(4, 0); p.a = 0.05f, p.r = 0.35f, p.vowelTime = 0.25f; return p; }(), 1, hook, 0, {0.45f, 0, 0.32f, 0.1f, 0.3f});
    w.play("a hum", Role::Lead, A, 0, 0, Read::Scale, bell(3, 2.6f, 0.3f), 1, hook, -1, {0.55f, 0, 0.4f}).drop = false;
    // B: rain on wide leaves.
    w.drum("b kick", Role::Kick, B, 1, 3, KickDnb, "x.........x.....|x.....x...x.....", -1).drop = false;
    w.drum("b snare", Role::Snare, B, 1, 3, SnareDnb, "....x..o.o..x...|....x..o.o..x..o", -3, {0.06f, 0.25f}).drop = false;
    w.drum("b hats", Role::Hat, B, 1, 3, HatC, "x.xox.xox.xox.xo", -1, {0, 0.05f, 0, 0, 0, 0.2f}).drop = false;
    w.drum("b wood", Role::Perc, B, 1, 3, Wood, "x.....x..x......|..x..x......x...", -2, {0.25f, 0, 0.35f, 0, 0, 0.45f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(480), 0, "1---..1-..8-..5-|1---..1-..7-..5-", 0, {0, 0, 0, 0.35f}).drop = false;
    w.play("b rhodes", Role::Chord, B, 0, 3, Read::Stab, rhodes(), 0, "x-----x---x-----", 2, {0.24f, 0, 0.1f, 0.2f, 0.5f});
    w.play("b flute", Role::Lead, B, 1, 3, Read::Scale, flute(), 1, hook, 1, {0.36f, 0, 0.28f});
    w.play("b harp", Role::Arp, B, 0, 3, Read::ChordTone, harp(1.8f, 0.52f), 1, "1.2.3.4.5.6.7.6.|5.6.5.4.3.4.3.2.", 0, {0.3f, 0, 0.2f, 0.1f, 0, 0.3f});
    w.play("b strings", Role::Pad, B, 0, 3, Read::Stab, strings(1500), 0, kHold, 0, {0.45f, 0, 0, 0.2f, 0.5f});
    w.guns(fmPluck(0.18f, 0.16f, 2), "1.3.5.3.2.4.5.4.", 1, harp(0.8f, 0.6f), "1.3.2.4.3.5.4.6.", 1);
    w.drop("x.....x...x.x...|x.....x...x.x.x.", 1900, 0, 1);
    return w.s;
}

Song pictureDisc() {
    const char* hook = "6.6.6.5.6.^1.6.5.|5--.5.3.5.6.5.3.|3.3.3.2.3.5.3.2.|1---..1.2.3.5-..|6.6.6.5.6.^1.6.5.|^2--.^1.6.5.6.^1.^2.|^1---..6.5---..3.|5---3---2---1---";
    Writer w("PICTURE DISC", 134, 53, {0, 2, 4, 5, 7, 9, 11}, 0.02f, {"Bbmaj7", "C", "Am7", "Dm7", "Bbmaj7", "C", "F", "C7sus4"}, hook);
    // A: the arcade after closing time.
    w.drum("a kick", Role::Kick, A, 1, 3, KickHouse, "x...x...x...x...|x...x...x...x.x.");
    w.drum("a snare", Role::Snare, A, 1, 3, SnareTight, kTwoFour, -2, {0.05f, 0.3f});
    w.drum("a hats", Role::Hat, A, 1, 3, HatC, "xoxoxoxoxoxoxoxo", -1, {0, 0, 0, 0, 0, -0.25f});
    w.drum("a open", Role::Hat, A, 3, 3, HatO, kOff, -1, {0, 0, 0, 0.1f, 0, 0.2f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, [] { Patch p = toy(620); p.sub = 0.6f, p.s = 0.35f, p.r = 0.06f; return p; }(), 0, "1.8.1.8.1.8.1.8.|1.8.1.8.1.8.5.7.", 0, {0, 0, 0, 0.25f});
    w.play("a chip", Role::Arp, A, 0, 3, Read::ChordTone, toy(1300), 1, "1235323565357653", 0, {0.14f, 0.05f, 0.22f, 0.22f, 0, 0.3f});
    w.play("a stab", Role::Chord, A, 2, 3, Read::Stab, silk(1500), 0, "x..x..x..x..x...", -1, {0.18f, 0, 0.12f, 0.35f, 0.2f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(900, 0.4f), 0, kHold, 1, {0.32f, 0, 0, 0.4f, 0.5f});
    w.play("a lead", Role::Lead, A, 2, 3, Read::Scale, [] { Patch p = warmLead(1700); p.wave = Wave::Square, p.a = 0.006f; return p; }(), 1, hook, 0, {0.22f, 0, 0.26f, 0.1f, 0.1f});
    w.play("a hum", Role::Lead, A, 0, 1, Read::Scale, bell(1, 1.4f, 0.45f), 1, hook, 0, {0.4f, 0, 0.3f}).drop = false;
    // B: sugar.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, "x..x..x...x..x..|x..x..x...x.x...").drop = false;
    w.drum("b snap", Role::Snare, B, 1, 3, Clap, "........x.......|........x.....o.", 0, {0.1f, 0.3f});
    w.drum("b hats", Role::Hat, B, 1, 3, HatC, "x.xox.xox.xox.xo", -1, {0, 0, 0, 0, 0, 0.2f});
    w.drum("b bongo", Role::Perc, B, 2, 3, Bongo, "x..x.x..x.x..x..", -1, {0, 0.25f, 0, 0, 0, 0.4f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(620), 0, "1--1--1---1--1--|1--1--1---5-7-8-", 0, {0, 0, 0, 0.4f}).drop = false;
    w.play("b saws", Role::Chord, B, 1, 3, Read::Stab, silk(1900), 0, "x--x--x---x--x--|x--x--x---x-x-x-", 0, {0.22f, 0, 0, 0.50f, 0.3f}).notes = 5;
    w.play("b bells", Role::Lead, B, 1, 3, Read::Scale, bell(0, 1.2f, 0.36f), 1, hook, 0, {0.28f, 0, 0.2f});
    w.play("b vox", Role::Lead, B, 3, 3, Read::Scale, voxChop(2, 0, 0.04f), 1, hook, -2, {0.28f, 0, 0.24f, 0.1f, 0.3f});
    w.play("b box", Role::Arp, B, 0, 3, Read::ChordTone, bell(1, 1.0f, 0.5f), 1, "1.3.2.4.3.5.4.6.|1.3.2.4.5.6.5.3.", 0, {0.26f, 0, 0.2f, 0, 0, -0.35f});
    w.play("b sky", Role::Pad, B, 0, 3, Read::Stab, strings(2000), 0, kHold, 0, {0.35f, 0, 0, 0.35f, 0.4f});
    w.guns(toy(1500), "1.3.5.6.5.3.4.2.", 1, bell(1, 0.7f, 0.5f), "1.2.3.5.4.6.5.3.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x.x.x.x", 2400, 0, 1);
    return w.s;
}

Song acetate() {
    const char* hook = "5-------....4-5-|7-----5-....3-4-|5-------....6-5-|3-------........|5-------....7-^1-|7-----5-....3-5-|4---5---4---2---|2---4---2---_7---";
    Writer w("ACETATE", 160, 59, {0, 2, 3, 5, 7, 8, 10}, 0.05f, {"Bm7", "Bm7", "Gmaj7", "Gmaj7", "Dadd9", "Dadd9", "A", "F#m7"}, hook);
    // A: under the aurora.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDnb, "x.........x.....|x.........x..x..", 0);
    w.drum("a snare", Role::Snare, A, 1, 3, SnareDnb, "....X.......X...|....X..o.o..X..o", -2, {0.06f, 0.22f});
    w.drum("a hats", Role::Hat, A, 1, 3, HatC, "x.x.x.xox.x.x.xo", -1, {0, 0.05f, 0, 0, 0, 0.2f});
    w.drum("a shuffle", Role::Hat, A, 3, 3, HatC, "..o..o....o..o..", -2, {0, 0.1f, 0, 0, 0, -0.35f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, swayBass(8, 340), 0, "1-------..1-----|1-----..5---1---", 0, {0, 0, 0, 0.35f, 0.1f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(880, 0.8f), 0, "x---------------|----------------", 1, {0.5f, 0, 0, 0.25f, 0.6f});
    w.play("a keys", Role::Chord, A, 1, 3, Read::Stab, rhodes(), 0, "x-----x---x-----", 0, {0.3f, 0, 0.15f, 0.15f, 0.5f});
    w.play("a harp", Role::Arp, A, 0, 3, Read::ChordTone, harp(1.8f, 0.5f), 1, "1.2.3.4.5.4.3.2.|1.3.4.5.6.5.4.3.", 0, {0.32f, 0, 0.3f, 0, 0, 0.3f});
    w.play("a choir", Role::Lead, A, 1, 3, Read::Scale, choir(3, 0), 1, hook, 0, {0.5f, 0, 0.2f, 0.1f, 0.4f});
    w.play("a lead", Role::Lead, A, 3, 3, Read::Scale, warmLead(1500), 1, hook, -2, {0.35f, 0, 0.35f, 0.1f});
    w.play("a hum", Role::Lead, A, 0, 0, Read::Scale, bell(3, 3.2f, 0.32f), 1, hook, 0, {0.6f, 0, 0.4f}).drop = false;
    // B: white, and very quiet at the edges.
    w.drum("b kick", Role::Kick, B, 1, 3, KickDnb, "x.....x...x.....|x..x......x.....", -1).drop = false;
    w.drum("b snare", Role::Snare, B, 1, 3, SnareTight, "....x..o....x.o.|....x..o.o..x...", -2, {0.08f, 0.3f}).drop = false;
    w.drum("b brush", Role::Hat, B, 1, 3, Shaker, "x.xox.xox.xox.xo", 0, {0, 0.05f, 0, 0, 0, -0.3f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(440), 0, "1-----1-..5-----|1-----1-..7-5---", 0, {0, 0, 0, 0.3f}).drop = false;
    w.play("b piano", Role::Chord, B, 1, 3, Read::Stab, piano(0.42f), 0, "x-----x---x-----|x-----x---x---x-", 1, {0.28f, 0.1f, 0.1f, 0.1f});
    w.play("b harp", Role::Lead, B, 1, 3, Read::Scale, harp(2.8f, 0.6f), 1, hook, 1, {0.36f, 0, 0.3f});
    w.play("b glass", Role::Arp, B, 0, 3, Read::ChordTone, bell(3, 1.4f, 0.38f), 1, "1.3.2.4.3.5.4.3.|3.5.4.6.5.4.2.3.", -1, {0.45f, 0, 0.3f, 0, 0, -0.35f});
    w.play("b strings", Role::Pad, B, 0, 3, Read::Stab, strings(1800), 0, "x---------------|----------------", 1, {0.4f, 0, 0, 0.2f, 0.4f});
    w.play("b hum", Role::Lead, B, 0, 0, Read::Scale, harp(3.6f, 0.5f), 1, hook, 1, {0.55f, 0, 0.3f}).drop = false;
    w.guns(fmPluck(0.20f, 0.12f, 2), "1.3.5.6.4.5.7.5.", 1, harp(0.7f, 0.65f), "1.4.2.5.3.6.4.7.", 1);
    w.drop("x-----x---x-----|x-----x---x-x-x-", 2100, 0, 1);
    return w.s;
}

Song goldenRecord() {
    const char* hook = "5--5--5-4-3-4-..|3--3--3-2-1-2-..|5--5--7-5-4-3-..|4--4--2-----.1.2|5--5--5-7-^1-7-..|6--6--5-4-3-4-..|6--6--^1-7-6-5-..|5-------4---2---";
    Writer w("GOLDEN RECORD", 140, 49, {0, 2, 3, 5, 7, 8, 10}, 0, {"C#m", "A", "E", "B", "C#m", "Amaj7", "F#m7", "G#7sus4"}, hook);
    // A: trance between the stars.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDeep, kFour);
    w.drum("a clap", Role::Snare, A, 2, 3, Clap, kTwoFour, 0, {0.14f, 0.2f}).drop = false;
    w.drum("a open", Role::Hat, A, 1, 3, HatO, kOff, 0, {0, 0, 0, 0.1f, 0, 0.1f});
    w.drum("a hats", Role::Hat, A, 2, 3, HatC, "xoxoxoxoxoxoxoxo", -2, {0, 0.05f, 0, 0, 0, -0.3f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, roundBass(340), 0, "..11..11..11..11|..11..11..11..18", 0, {0, 0, 0, 0.5f});
    w.play("a gate", Role::Chord, A, 2, 3, Read::Stab, silk(1500), 0, "x.x.x.x.x.x.x.x.|x.x.x.x.x.x.x.xx", -1, {0.26f, 0, 0.12f, 0.45f, 0.3f});
    w.play("a arp", Role::Arp, A, 0, 3, Read::ChordTone, singArp(840, 2.5f, 0.12f), 1, "1235325312356532", 0, {0.26f, 0, 0.32f, 0.25f, 0, 0.25f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(860, 0.9f), 0, kHold, 1, {0.5f, 0, 0, 0.40f, 0.5f});
    w.play("a lead", Role::Lead, A, 2, 3, Read::Scale, bigLead(2000), 1, hook, 0, {0.34f, 0, 0.32f, 0.2f, 0.2f});
    w.play("a hum", Role::Lead, A, 0, 1, Read::Scale, bell(0, 2.8f, 0.32f), 1, hook, 0, {0.55f, 0, 0.4f}).drop = false;
    // B: inside the sun.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour).drop = false;
    w.drum("b snare", Role::Snare, B, 1, 3, SnareFat, kTwoFour, -2, {0.2f, 0.2f});
    w.drum("b timpani", Role::Perc, B, 1, 3, TomL, "x.....x...x.....|x.....x...x.x.x.", 2, {0.3f, 0.2f});
    w.drum("b tamb", Role::Hat, B, 2, 3, Tamb, "..x...x...x...x.", -1, {0, 0.1f, 0, 0, 0, 0.35f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(560), 0, "1---1---1---1---|1---1---5---7---", 0, {0, 0, 0, 0.35f}).drop = false;
    w.play("b choir", Role::Pad, B, 0, 3, Read::Stab, choir(0, 5), 0, kHold, 3, {0.45f, 0, 0, 0.2f, 0.4f});
    w.play("b brass", Role::Chord, B, 2, 3, Read::Stab, brass(1200), 0, "x-----x---x-----|x-----x---x-x-x-", 0, {0.28f, 0.1f, 0, 0.2f});
    w.play("b horn", Role::Lead, B, 1, 3, Read::Scale, brass(1500), 1, hook, 0, {0.34f, 0, 0.18f, 0.1f});
    w.play("b piano", Role::Arp, B, 0, 3, Read::ChordTone, piano(0.45f), 1, "1.3.5.3.4.6.5.3.", 0, {0.28f, 0.1f, 0.1f, 0.1f, 0, -0.3f});
    w.play("b hum", Role::Lead, B, 0, 0, Read::Scale, choir(4, 0), 1, hook, 1, {0.6f, 0, 0.2f}).drop = false;
    w.guns(singArp(900, 2.2f, 0.10f), "1.3.5.6.5.3.4.2.", 1, bell(1, 0.8f, 0.45f), "1.3.4.6.5.4.3.2.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x.xx.xx", 2300, 0, 1);
    return w.s;
}

Song runOut() {
    const char* hook = "5..5..4...3.4...|5..4..3.....2.3.|7..7..5...4.5...|2..2..2---..3.4.|5..5..4...3.4...|^1..7..6---..5.6.|7..^1..^2...^1.7...|#7-------....5.7.";
    Writer w("RUN-OUT", 148, 57, {0, 2, 3, 5, 7, 8, 10}, 0.02f, {"Am", "Fmaj7", "C", "G", "Am", "Fmaj7", "G", "E7"}, hook);
    // A: the void. The first record's tune, from very far away.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDeep, kFour);
    w.drum("a clap", Role::Snare, A, 2, 3, Clap, kTwoFour, 0, {0.3f, 0.2f}).drop = false;
    w.drum("a hats", Role::Hat, A, 2, 3, HatC, "..x...x...x...xo", 0, {0.05f, 0, 0, 0, 0, 0.2f});
    w.drum("a rim", Role::Perc, A, 1, 3, Rim, "...x..x....x..x.", -2, {0.35f, 0, 0.45f, 0, 0, 0.35f});
    w.drum("a boom", Role::Perc, A, 1, 3, TomL, "x...............|................", 3, {0.6f, 0.2f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, roundBass(280), 0, "..1...1...1...1.|..1...1...1..18.", 0, {0, 0, 0, 0.5f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(700, 1.4f), 0, kHold, 1, {0.55f, 0, 0, 0.45f, 0.5f});
    w.play("a keys", Role::Chord, A, 2, 3, Read::Stab, rhodes(), 0, "x-------x---x---", 0, {0.4f, 0, 0.2f, 0.2f, 0.5f});
    w.play("a arp", Role::Arp, A, 0, 3, Read::ChordTone, singArp(600, 2.5f, 0.16f), 1, "1235323212354323", 0, {0.32f, 0, 0.42f, 0.25f, 0, -0.2f});
    w.play("a lead", Role::Lead, A, 2, 3, Read::Scale, warmLead(1400), 1, hook, 0, {0.42f, 0, 0.36f, 0.2f});
    w.play("a hum", Role::Lead, A, 0, 1, Read::Scale, bell(3, 3.6f, 0.32f), 1, hook, -1, {0.7f, 0, 0.45f}).drop = false;
    // B: the blank page.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour, -1).drop = false;
    w.drum("b clap", Role::Snare, B, 2, 3, Clap, kTwoFour, -1, {0.25f, 0.25f});
    w.drum("b shaker", Role::Hat, B, 1, 3, Shaker, "xoXoxoXoxoXoxoXo", -1, {0, 0, 0, 0, 0, -0.3f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(460), 0, "1--1--1.8--1--5-", 0, {0, 0, 0, 0.4f}).drop = false;
    w.play("b piano", Role::Lead, B, 0, 3, Read::Scale, piano(0.45f), 1, hook, 2, {0.35f, 0.1f, 0.15f});
    w.play("b left", Role::Arp, B, 0, 3, Read::ChordTone, piano(0.36f), 0, "1-3-4-3-2-3-4-3-", 1, {0.3f, 0.1f, 0, 0.1f, 0, -0.2f});
    w.play("b chords", Role::Chord, B, 2, 3, Read::Stab, silk(1300), 0, "x-------x-------", -1, {0.35f, 0, 0, 0.35f, 0.3f});
    w.play("b strings", Role::Pad, B, 1, 3, Read::Stab, strings(1700), 0, kHold, 1, {0.45f, 0, 0, 0.3f, 0.4f});
    w.play("b choir", Role::Pad, B, 3, 3, Read::Stab, choir(4, 0), 0, kHold, 2, {0.5f, 0, 0, 0.25f, 0.4f});
    w.guns(fmPluck(0.22f, 0.12f, 2), "1.4.2.5.3.6.4.5.", 1, piano(0.5f), "1.3.5.4.2.6.5.3.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x.x.xx.", 2200, 0, 1);
    return w.s;
}

Song g_songs[kSongs];
bool g_made = false;

}  // namespace

const Song& song(int i) {
    if (!g_made) {
        g_songs[1] = firstPress(), g_songs[2] = warped(), g_songs[3] = deepCut(), g_songs[4] = lockedGroove(), g_songs[5] = whiteLabel();
        g_songs[6] = dubplate(), g_songs[7] = pictureDisc(), g_songs[8] = acetate(), g_songs[9] = goldenRecord(), g_songs[10] = runOut();
        g_songs[0] = g_songs[1];
        g_made = true;
    }
    return g_songs[clampv(i, 0, kSongs - 1)];
}

}  // namespace rv::snd
